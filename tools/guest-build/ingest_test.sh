#!/usr/bin/env bash
# Synthetic-only harness: fake API/release locally, never uses a GitHub token.
set -euo pipefail
root=$(mktemp -d "${RUNNER_TEMP:-/tmp}/pitaya-ingest-test.XXXX")
trap 'rm -rf "$root"' EXIT
mkdir "$root/bin"
python3 tools/guest-build/fixture.py "$root/original.elf"
printf '{"repository":{"private":true}}\n' >"$root/event.json"
export ORIGINAL_FIXTURE="$root/original.elf" GITHUB_EVENT_PATH="$root/event.json"
export GITHUB_REPOSITORY=synthetic/fixture
unset GH_TOKEN GITHUB_TOKEN
cat >"$root/bin/gh" <<'SH'
#!/usr/bin/env bash
set -euo pipefail
if [[ "$1" == api && "$2" == repos/synthetic/fixture ]];then echo true
elif [[ "$1" == api && "$2" == repos/synthetic/fixture/releases/tags/assets-v1 ]];then
  if [[ "$4" == *"@tsv"* ]];then printf 'fixture.suprx\t128\tsha256:%s\n' "$(sha256sum "$ORIGINAL_FIXTURE" | cut -d' ' -f1)";exit 0;fi
  if [[ "${BAD_DIGEST:-0}" == 1 ]];then printf 'sha256:%064d\n' 0;else printf 'sha256:%s\n' "$(sha256sum "$ORIGINAL_FIXTURE" | cut -d' ' -f1)";fi
elif [[ "$1" == release && "$2" == download && "$3" == assets-v1 && "$4" == --repo && "$5" == synthetic/fixture && "$6" == --pattern && ( "$7" == eboot.bin || "$7" == fixture.suprx ) && "$8" == --dir ]];then
  cp "$ORIGINAL_FIXTURE" "$9/$7"
else exit 1;fi
SH
chmod +x "$root/bin/gh"
export PATH="$root/bin:$PATH"
bash tools/guest-build/download.sh "$root/input" "$root/report"
cmp "$ORIGINAL_FIXTURE" "$root/input/eboot.bin"
cmp "$ORIGINAL_FIXTURE" "$root/input/sce_module/fixture.suprx"
test "$(cat "$root/input/input.sha256")" = "$(sha256sum "$ORIGINAL_FIXTURE" | cut -d' ' -f1)"
if BAD_DIGEST=1 bash tools/guest-build/download.sh "$root/bad" "$root/failure";then exit 1;fi
grep -Fx 'reason=release integrity mismatch' "$root/failure/compatibility.txt"
if grep -Eq '[0-9a-f]{64}|original\.elf|eboot\.bin' "$root/failure/compatibility.txt";then exit 1;fi
printf '{"repository":{"private":false}}\n' >"$root/event.json"
if bash tools/guest-build/download.sh "$root/blocked" "$root/blocked-report";then exit 1;fi
test ! -e "$root/blocked"
test ! -e "$root/blocked-report"
echo 'Synthetic ingestion, digest mismatch and fail-closed public path verified'
