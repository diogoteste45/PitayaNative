#!/usr/bin/env bash
set -euo pipefail
root=$(pwd)
temp=$(mktemp -d)
trap 'rm -rf "$temp"' EXIT
git init -q "$temp/headers"
git -C "$temp/headers" fetch --depth 1 https://github.com/vitasdk/vita-headers.git c00157c2abd6dfa05c126e7f2f4efb29e8431ba6
git -C "$temp/headers" checkout -q FETCH_HEAD
test "$(git -C "$temp/headers" rev-parse HEAD)" = c00157c2abd6dfa05c126e7f2f4efb29e8431ba6
python3 -m venv "$temp/venv"
"$temp/venv/bin/pip" -q install PyYAML==6.0.2
"$temp/venv/bin/python" tools/generate_nid_names.py "$temp/headers" "$root/generated/nids/names.inc"
mkdir -p launcher/app/src/main/assets
cp "$temp/headers/LICENSE.md" launcher/app/src/main/assets/vitasdk-nid-license.txt
