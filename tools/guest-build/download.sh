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
# GitHub release assets are flat: only standalone .suprx files, never an archive or data/.
module_list=$(gh api "repos/$GITHUB_REPOSITORY/releases/tags/assets-v1" --jq '.assets[] | select(.name | test("^[A-Za-z0-9_.-]+[.]suprx$";"i")) | [.name,.size,(.digest // "")] | @tsv' 2>/dev/null) || failure 'module metadata unavailable' "${2:-}"
mkdir -p "$1/sce_module"
count=0;total=0
while IFS="$(printf '\t')" read -r name size digest;do
  [[ -n "$name" ]] || continue
  [[ "$name" =~ ^[A-Za-z0-9_.-]+\.[sS][uU][pP][rR][xX]$ && "$name" != .* && "$size" =~ ^[0-9]{1,8}$ ]] || failure 'invalid module metadata' "${2:-}"
  count=$((count+1));total=$((total+size))
  ((count<=7 && total<=67108864)) || failure 'module count or size limit' "${2:-}"
  bash tools/guest-build/guard.sh
  gh release download assets-v1 --repo "$GITHUB_REPOSITORY" --pattern "$name" --dir "$1/sce_module" >/dev/null 2>&1 || failure 'module download failed' "${2:-}"
  [[ "$(stat -c %s "$1/sce_module/$name")" == "$size" ]] || failure 'module size mismatch' "${2:-}"
  # Module format is reported by the native loader rather than hidden at ingress.
  actual=$(sha256sum "$1/sce_module/$name" | cut -d' ' -f1)
  if [[ -n "$digest" ]];then [[ "$digest" == "sha256:$actual" ]] || failure 'module integrity mismatch' "${2:-}";fi
done <<<"$module_list"
echo "Private input validation passed; optional module count=$count"
