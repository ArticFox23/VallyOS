#!/usr/bin/env bash
# Creates the update signing key pair and the public-key header compiled into the kernel.
# The PRIVATE key never goes into the repository: store it only as the GitHub Actions secret
# VUS_SIGNING_KEY. Usage: tools/vus_generate_key.sh [private-key-file]
set -euo pipefail
cd "$(dirname "$0")/.."
private=${1:-vus-private.pem}
if [[ -e "$private" ]]; then echo "$private already exists; refusing to overwrite it." >&2; exit 1; fi
umask 077
openssl genpkey -algorithm EC -pkeyopt ec_paramgen_curve:prime256v1 -out "$private"
openssl pkey -in "$private" -pubout -out "${private%.pem}-public.pem"
python3 tools/vus_key_header.py "${private%.pem}-public.pem" > kernel/update_key.h
cat <<EOF

Done.
  * kernel/update_key.h now holds the PUBLIC key: commit it on main, beta and deve.
  * Keep $private secret and backed up. If it is lost, installed systems cannot accept new updates.
  * Add it to GitHub:  gh secret set VUS_SIGNING_KEY < $private
    (or Settings > Secrets and variables > Actions > New repository secret, paste the whole file)
  * Delete the local copy when it is stored safely.
EOF
