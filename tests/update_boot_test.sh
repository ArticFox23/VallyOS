#!/usr/bin/env bash
# End-to-end test of the in-system update path under QEMU/OVMF:
#   1. a boot-media kernel (build 1) stages a signed update (build 2) found on the VOFS disk,
#   2. the next boot verifies and starts the update image, which confirms itself,
#   3. a following reset still starts the installed update,
#   4. an update image that never finishes starting (build 3) is rolled back to build 1.
# Uses an ephemeral signing key; kernel/update_key.h is restored afterwards.
set -euo pipefail
cd "$(dirname "$0")/.."
OUT=${OUT:-build/update-test}
OVMF_CODE=${OVMF_CODE:-/usr/share/OVMF/OVMF_CODE_4M.fd}
OVMF_VARS=${OVMF_VARS:-/usr/share/OVMF/OVMF_VARS_4M.fd}
rm -rf "$OUT"; mkdir -p "$OUT"
cp kernel/update_key.h "$OUT/update_key.h.orig"
trap 'cp "$OUT/update_key.h.orig" kernel/update_key.h' EXIT

openssl genpkey -algorithm EC -pkeyopt ec_paramgen_curve:prime256v1 -out "$OUT/private.pem" 2>/dev/null
openssl pkey -in "$OUT/private.pem" -pubout -out "$OUT/public.pem"
python3 tools/vus_key_header.py "$OUT/public.pem" > kernel/update_key.h

build() {  # name version extra-cflags
  make -s BUILD_DIR="$OUT/b$1" VALLY_BUILD_VERSION="$2" EXTRA_CFLAGS="$3" all >/dev/null
}
build 1 1 "-DVALLY_UPDATE_SELFTEST"
build 2 2 "-DVALLY_UPDATE_SELFTEST"
build 3 3 "-DVALLY_UPDATE_SELFTEST -DVALLY_UPDATE_TEST_HANG"

cc -std=c11 -Ikernel tools/vofs_put.c kernel/fs.c kernel/partition.c -o "$OUT/vofs_put" 2>/dev/null

run_scenario() {  # name update-build-dir
  local name=$1 update=$2 version=$3
  python3 tools/vus_manifest.py sign "$OUT/$update/EFI/VALLYOS/KERNEL.EFI" "$OUT/private.pem" "$OUT/$name-UPDATE" "$version" >/dev/null
  DISK_SIZE_MIB=128 bash tools/make-disk-image.sh "$OUT/$name.img" "$OUT/b1/EFI/BOOT/BOOTX64.EFI" "$OUT/b1/EFI/VALLYOS/KERNEL.EFI" >/dev/null
  "$OUT/vofs_put" "$OUT/$name.img" DOCUMENTS UPDATE.EFI "$OUT/$update/EFI/VALLYOS/KERNEL.EFI" >/dev/null
  "$OUT/vofs_put" "$OUT/$name.img" DOCUMENTS UPDATE.VUS "$OUT/$name-UPDATE.vus" >/dev/null
  "$OUT/vofs_put" "$OUT/$name.img" DOCUMENTS UPDATE.SIG "$OUT/$name-UPDATE.sig" >/dev/null
  cp "$OVMF_VARS" "$OUT/$name-vars.fd"
  qemu_start "$name" "$OUT/$name.log"
}
qemu_start() {  # name logfile
  local name=$1
  : > "$2"
  qemu-system-x86_64 -machine pc -accel tcg -m 512M -vga std -net none \
    -drive if=pflash,format=raw,unit=0,readonly=on,file="$OVMF_CODE" \
    -drive if=pflash,format=raw,unit=1,file="$OUT/$name-vars.fd" \
    -drive file="$OUT/$name.img",format=raw,if=ide,index=0 -boot order=c \
    -display none -serial none -monitor unix:"$OUT/$name.sock",server,nowait \
    -debugcon file:"$2" -global isa-debugcon.iobase=0xe9 >/dev/null 2>&1 &
  QPID=$!
}
wait_for() {  # log pattern seconds
  for _ in $(seq 1 "$3"); do grep -q "$2" "$1" 2>/dev/null && return 0; sleep 1; done
  echo "TIMEOUT waiting for '$2'"; cat "$1"; kill "$QPID" 2>/dev/null || true; exit 1
}
reset_vm() { python3 - "$1" <<'PY'
import socket,sys,time
s=socket.socket(socket.AF_UNIX);s.settimeout(5);s.connect(sys.argv[1]);s.recv(4096)
s.sendall(b"system_reset\n");time.sleep(0.5);s.close()
PY
}

echo "== scenario 1: good update (build 1 -> 2)"
run_scenario good b2 2
wait_for "$OUT/good.log" "VALLY_UPDATE_STAGED" 120
wait_for "$OUT/good.log" "VALLY_UPDATE_CONFIRMED" 120
grep -q "VALLY_UPDATE_CHAIN slot=1" "$OUT/good.log"
tail -n1 <(grep "VALLY_BUILD" "$OUT/good.log") | grep -q "VALLY_BUILD 2"
echo "   staged, chain-loaded, confirmed: OK"
before=$(grep -c "VALLY_UPDATE_CHAIN slot=1" "$OUT/good.log")
reset_vm "$OUT/good.sock"
for _ in $(seq 1 120); do [ "$(grep -c 'VALLY_UPDATE_CHAIN slot=1' "$OUT/good.log")" -gt "$before" ] && break; sleep 1; done
[ "$(grep -c 'VALLY_UPDATE_CHAIN slot=1' "$OUT/good.log")" -gt "$before" ]
for _ in $(seq 1 120); do [ "$(grep -c 'VALLY_BUILD 2' "$OUT/good.log")" -ge 2 ] && break; sleep 1; done
[ "$(grep -c 'VALLY_BUILD 2' "$OUT/good.log")" -ge 2 ]
if [ "$(grep -c 'VALLY_UPDATE_CONFIRMED' "$OUT/good.log")" -ne 1 ]; then echo "confirmed more than once"; exit 1; fi
echo "   installed update starts again after reset: OK"
kill "$QPID" 2>/dev/null || true; wait "$QPID" 2>/dev/null || true

echo "== scenario 3: a tampered installed image is refused at boot"
python3 -c "
import sys
d=bytearray(open(sys.argv[1],'rb').read());d[len(d)//2]^=0xff;open(sys.argv[2],'wb').write(d)" "$OUT/b2/EFI/VALLYOS/KERNEL.EFI" "$OUT/tampered.efi"
"$OUT/vofs_put" "$OUT/good.img" DOCUMENTS VUS1.EFI "$OUT/tampered.efi" >/dev/null
qemu_start good "$OUT/tamper.log"
wait_for "$OUT/tamper.log" "VALLY_UPDATE_INSTALLED_IMAGE_INVALID" 120
wait_for "$OUT/tamper.log" "VALLY_BUILD 1" 120
if grep -q "VALLY_BUILD 2" "$OUT/tamper.log"; then echo "tampered image was executed!"; exit 1; fi
echo "   tampered image rejected, boot-media kernel runs: OK"
kill "$QPID" 2>/dev/null || true; wait "$QPID" 2>/dev/null || true

echo "== scenario 2: update that never starts (build 3) is rolled back"
run_scenario bad b3 3
wait_for "$OUT/bad.log" "VALLY_UPDATE_HANG" 120
n=$(grep -c "VALLY_BUILD 1" "$OUT/bad.log")
reset_vm "$OUT/bad.sock"
for _ in $(seq 1 120); do [ "$(grep -c 'VALLY_BUILD 1' "$OUT/bad.log")" -gt "$n" ] && break; sleep 1; done
[ "$(grep -c 'VALLY_BUILD 1' "$OUT/bad.log")" -gt "$n" ]
echo "   rolled back to the boot-media kernel: OK"
kill "$QPID" 2>/dev/null || true; wait "$QPID" 2>/dev/null || true
echo "UPDATE BOOT TESTS PASSED"
