#!/usr/bin/env python3
"""Print a kernel header containing an offline P-256 public key."""
import pathlib
import sys
from vus_manifest import check_key, openssl, P256_SPKI

if len(sys.argv) != 2:
    raise SystemExit("usage: vus_key_header.py public-key.pem")
key = pathlib.Path(sys.argv[1])
check_key(key, True)
der = openssl("pkey", "-pubin", "-in", key, "-pubout", "-outform", "DER")
point = b"\x04" + der[len(P256_SPKI):]
print("#ifndef VALLY_UPDATE_KEY_H\n#define VALLY_UPDATE_KEY_H")
print("static const unsigned char vally_update_public_key[65]={" +
      ",".join("0x%02x" % x for x in point) + "};")
print("#endif")
