#!/usr/bin/env bash
set -euo pipefail
umask 077
bash tools/guest-build/guard.sh
input=$(realpath "$1")
output=$(realpath "$2")
test -f "$output/libguest.so"
native=launcher/app/src/main/jniLibs/arm64-v8a
assets=launcher/app/src/main/assets
mkdir -p "$native" "$assets"
trap 'rm -f "$native/libpitaya_guest_boot.so" "$assets/pitaya-guest.sha256"' EXIT
cp "$output/libguest.so" "$native/libpitaya_guest_boot.so"
python3 - "$input" "$assets/pitaya-guest.sha256" <<'PY'
import hashlib,pathlib,sys
root=pathlib.Path(sys.argv[1])
def digest(p):
    with p.open('rb') as f:
        return hashlib.file_digest(f,'sha256').hexdigest()
modules=sorted(digest(p) for p in (root/'sce_module').iterdir() if p.is_file() and p.suffix.lower()=='.suprx')
assert len(modules)<=7
pathlib.Path(sys.argv[2]).write_text('\n'.join([digest(root/'eboot.bin'),*modules])+'\n')
PY
cmake -S . -B build-boot-host -G Ninja -DCMAKE_BUILD_TYPE=Release >"$output/package.log" 2>&1
cmake --build build-boot-host --target cfg-fixture import-fixture tls-fixture --parallel 2 >>"$output/package.log" 2>&1
build-boot-host/recomp/cfg-fixture generated/fixture >>"$output/package.log" 2>&1
build-boot-host/recomp/import-fixture generated/import >>"$output/package.log" 2>&1
build-boot-host/recomp/tls-fixture generated/tls >>"$output/package.log" 2>&1
gradle --no-daemon -p launcher assembleDebug >>"$output/package.log" 2>&1
apk=launcher/app/build/outputs/apk/debug/app-debug.apk
unzip -Z1 "$apk" | grep -Fxq lib/arm64-v8a/libpitaya_guest_boot.so
unzip -Z1 "$apk" | grep -Fxq assets/pitaya-guest.sha256
bash tools/guest-build/guard.sh
cp "$apk" "$output/PitayaNative-first-boot.apk"
printf 'apk=packaged_not_executed\n' >>"$output/compatibility.txt"
echo 'Private first-boot APK packaged; guest execution is not validated.'
