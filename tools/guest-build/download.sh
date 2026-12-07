#!/usr/bin/env bash
set -euo pipefail
umask 077
bash tools/guest-build/guard.sh
mkdir -p "$1"
failure(){
  if [[ -n "${2:-}" ]]; then mkdir -p "$2";printf 'pitaya-compat-v1\nloader=failed\nreason=%s\n' "$1" >"$2/compatibility.txt";fi
  echo 'Private input rejected; no raw output';exit 1
}
# Never expose release metadata or asset digest in the runner log.
expected=$(gh api "repos/$GITHUB_REPOSITORY/releases/tags/assets-v1" --jq '.assets[] | select(.name == "eboot.bin") | .digest' 2>/dev/null) || failure 'release unavailable' "${2:-}"
gh release download assets-v1 --repo "$GITHUB_REPOSITORY" --pattern eboot.bin --dir "$1" >/dev/null 2>&1 || failure 'release input unavailable' "${2:-}"
python3 tools/guest-build/validate.py "$1/eboot.bin" "$1/input.sha256" || failure 'invalid input header or size' "${2:-}"
if [[ -n "$expected" && "$expected" != null ]]; then
  [[ "$expected" =~ ^sha256:[a-f0-9]{64}$ ]] || failure 'invalid release integrity metadata' "${2:-}"
  [[ "$expected" == "sha256:$(cat "$1/input.sha256")" ]] || failure 'release integrity mismatch' "${2:-}"
fi
echo 'Private input validation passed'
