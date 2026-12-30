#!/usr/bin/env python3
"""Create and verify VUS1 manifests with an offline OpenSSL P-256 key."""
import argparse
import hashlib
import pathlib
import struct
import subprocess
import tempfile

P256_SPKI = bytes.fromhex("3059301306072a8648ce3d020106082a8648ce3d03010703420004")


def openssl(*args, data=None):
    return subprocess.run(["openssl", *map(str, args)], input=data, capture_output=True,
                          check=True).stdout


def digest(path):
    h = hashlib.sha256()
    size = 0
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(1024 * 1024), b""):
            size += len(chunk)
            if size > 0xffffffff:
                raise ValueError("image exceeds VUS1 size limit")
            h.update(chunk)
    if not size:
        raise ValueError("empty image")
    return size, h.digest()


def check_key(path, public):
    args = ["pkey", "-in", path, "-pubout", "-outform", "DER"]
    if public:
        args.insert(1, "-pubin")
    der = openssl(*args)
    if len(der) != len(P256_SPKI) + 64 or not der.startswith(P256_SPKI):
        raise ValueError("expected an uncompressed P-256 key")


def raw_signature(der):
    if len(der) < 8 or der[0] != 0x30 or der[1] != len(der) - 2:
        raise ValueError("invalid ECDSA sequence")
    pos = 2
    values = []
    for _ in range(2):
        if pos + 2 > len(der) or der[pos] != 2:
            raise ValueError("invalid ECDSA integer")
        n = der[pos + 1]
        pos += 2
        value = der[pos:pos + n]
        pos += n
        if not value or len(value) != n or value[0] & 0x80:
            raise ValueError("invalid ECDSA integer")
        value = value.lstrip(b"\0")
        if len(value) > 32:
            raise ValueError("signature is not P-256")
        values.append(value.rjust(32, b"\0"))
    if pos != len(der):
        raise ValueError("trailing signature data")
    return b"".join(values)


def der_signature(raw):
    if len(raw) != 64:
        raise ValueError("expected 64-byte signature")
    parts = []
    for value in (raw[:32], raw[32:]):
        value = value.lstrip(b"\0") or b"\0"
        if value[0] & 0x80:
            value = b"\0" + value
        parts.append(b"\x02" + bytes([len(value)]) + value)
    body = b"".join(parts)
    return b"\x30" + bytes([len(body)]) + body


def sign(image, key, prefix, version):
    if not 0 < version <= 0xffffffff:
        raise ValueError("version must be a positive uint32")
    check_key(key, False)
    size, h = digest(image)
    manifest = struct.pack("<4sII32s", b"VUS1", version, size, h)
    signature = raw_signature(openssl("dgst", "-sha256", "-sign", key, data=manifest))
    paths = [pathlib.Path(str(prefix) + ext) for ext in (".vus", ".sig")]
    created = []
    try:
        for path, data in zip(paths, (manifest, signature)):
            with path.open("xb") as f:
                created.append(path)
                f.write(data)
    except Exception:
        for path in created:
            path.unlink()
        raise


def verify(image, key, manifest_path, signature_path, minimum):
    check_key(key, True)
    manifest = manifest_path.read_bytes()
    if len(manifest) != 44:
        raise ValueError("invalid manifest length")
    magic, version, size, h = struct.unpack("<4sII32s", manifest)
    actual_size, actual_hash = digest(image)
    if magic != b"VUS1" or version <= minimum or (size, h) != (actual_size, actual_hash):
        raise ValueError("manifest does not match image or version policy")
    with tempfile.TemporaryDirectory() as tmp:
        sig = pathlib.Path(tmp) / "signature.der"
        sig.write_bytes(der_signature(signature_path.read_bytes()))
        openssl("dgst", "-sha256", "-verify", key, "-signature", sig, data=manifest)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="command", required=True)
    s = commands.add_parser("sign")
    s.add_argument("image", type=pathlib.Path)
    s.add_argument("private_key", type=pathlib.Path)
    s.add_argument("prefix", type=pathlib.Path)
    s.add_argument("version", type=int)
    v = commands.add_parser("verify")
    v.add_argument("image", type=pathlib.Path)
    v.add_argument("public_key", type=pathlib.Path)
    v.add_argument("manifest", type=pathlib.Path)
    v.add_argument("signature", type=pathlib.Path)
    v.add_argument("--minimum", type=int, default=0)
    a = parser.parse_args()
    try:
        if a.command == "sign":
            sign(a.image, a.private_key, a.prefix, a.version)
        else:
            verify(a.image, a.public_key, a.manifest, a.signature, a.minimum)
    except (ValueError, OSError, subprocess.CalledProcessError) as exc:
        parser.exit(1, "VUS: " + str(exc) + "\n")
    print("VUS OK")


if __name__ == "__main__":
    main()
