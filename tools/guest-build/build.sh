#!/usr/bin/env bash
# Shared guest pipeline; production workflow gates privacy; synthetic CI uses fixed original input.
set -euo pipefail
umask 077
mode=${4:-build}
[[ "$mode" == build || "$mode" == report || "$mode" == boot ]]
src=$(realpath "$1")
input=$(realpath "$2")
mkdir -p "$3"
out=$(realpath "$3")
work=$(mktemp -d "${RUNNER_TEMP:-/tmp}/pitaya-build.XXXXXXXX")
trap 'rm -rf -- "$work"' EXIT
test -f "$input"
python3 "$src/tools/guest-build/validate.py" "$input" "$work/input.sha256" || { printf 'pitaya-compat-v1\nloader=failed\nreason=invalid input header or size\n' >"$out/compatibility.txt"; exit 1; }
cmake -S "$src" -B "$work/host" -G Ninja -DCMAKE_BUILD_TYPE=Release >"$work/host.log" 2>&1 || { echo 'Host configuration failed'; exit 1; }
cmake --build "$work/host" --target pitaya-recomp pitaya-compat --parallel 2 >>"$work/host.log" 2>&1 || { echo 'Host build failed'; exit 1; }
# Static report is allowlisted metadata only; no guest execution.
"$work/host/engine/pitaya-compat" "$input" "$out/compatibility.txt" "$(dirname "$input")/sce_module" >"$work/analysis.log" 2>&1 || {
  echo "Static loader rejected input; see sanitized compatibility report"
  # Only fixed, allowlisted categories, not arbitrary raw compiler output.
  if grep -Fxq 'reason=encrypted SELF' "$out/compatibility.txt";then echo 'Encrypted SELF: plaintext executable required';fi
  if grep -Fxq 'reason=unknown SELF compression' "$out/compatibility.txt";then echo 'Unsupported SELF compression';fi
  if grep -Fxq 'reason=invalid compressed plaintext segment' "$out/compatibility.txt";then echo 'Invalid or truncated compressed plaintext segment';fi
  exit 1
}
if [[ "$mode" == report ]]; then printf 'generation=not_requested\n' >>"$out/compatibility.txt"; exit 0; fi
# Raw diagnostics may contain operands, bytes or module names; never upload.
shopt -s nullglob nocaseglob
modules=("$(dirname "$input")"/sce_module/*.suprx)
flags=()
if [[ "$mode" == boot ]];then flags=(--first-boot);printf 'generation_mode=first_boot_explicit_traps\n' >>"$out/compatibility.txt";fi
if ! "$work/host/recomp/pitaya-recomp" "${flags[@]}" "$input" "$work/guest" "${modules[@]}" >"$work/recomp.log" 2>&1; then
  printf 'generation=failed\n' >>"$out/compatibility.txt"
  echo 'Guest generation failed (raw output suppressed)'
  exit 1
fi
printf 'generation=success\n' >>"$out/compatibility.txt"
cmake -S "$work/guest" -B "$work/native" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE="$ANDROID_HOME/ndk/27.2.12479018/build/cmake/android.toolchain.cmake" -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-26 >"$work/native.log" 2>&1 || { printf 'build=configuration_failed\n' >>"$out/compatibility.txt"; echo 'ARM64 configuration failed'; exit 1; }
cmake --build "$work/native" --parallel 2 >>"$work/native.log" 2>&1 || { printf 'build=compilation_failed\n' >>"$out/compatibility.txt"; echo 'ARM64 compilation failed'; exit 1; }
cp "$work/native/libguest.so" "$out/libguest.so"
(cd "$out" && sha256sum libguest.so >SHA256SUMS)
printf 'build=success\n' >>"$out/compatibility.txt"
echo 'ARM64 guest library built (not executed)'
