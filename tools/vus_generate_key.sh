#!/usr/bin/env bash
# One-time setup of the update signing key.
#   * creates the key pair,
#   * tries to store the PRIVATE key as the GitHub secret VUS_SIGNING_KEY (needs `gh` with admin rights),
#   * otherwise prints it so you can paste it in GitHub: Settings > Secrets and variables > Actions > New repository secret.
# Nothing has to be committed: the CI derives the public key from the secret for every build.
# Usage: tools/vus_generate_key.sh [private-key-file]
set -euo pipefail
cd "$(dirname "$0")/.."
private=${1:-vus-private.pem}
if [[ -e "$private" ]]; then echo "$private already exists; refusing to overwrite it." >&2; exit 1; fi
umask 077
openssl genpkey -algorithm EC -pkeyopt ec_paramgen_curve:prime256v1 -out "$private"
echo "Key created: $private (keep it secret and backed up; it is ignored by git)."
if command -v gh >/dev/null 2>&1 && gh secret set VUS_SIGNING_KEY < "$private" 2>/dev/null; then
  echo "Secret VUS_SIGNING_KEY stored on GitHub. Done: push any commit to build a ISO that can update."
else
  cat <<EOF

Could not store the secret automatically (normal inside a Codespace). Do it by hand, it takes one minute:
  1. Open the repository on github.com > Settings > Secrets and variables > Actions > New repository secret
  2. Name:  VUS_SIGNING_KEY
  3. Value: paste ALL of the text between (and including) the BEGIN/END lines below
  4. Save, then push any commit (or re-run the build) on main, beta and deve.
  5. Finally delete the local file:  rm $private   (after keeping a private backup)

EOF
  cat "$private"
fi
