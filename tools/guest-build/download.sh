#!/usr/bin/env bash
set -euo pipefail
umask 077
bash tools/guest-build/guard.sh
mkdir -p "$1"
# No asset names, paths or digests in logs; no guest artifact from ingestion.
gh release download assets-v1 --repo "$GITHUB_REPOSITORY" --pattern eboot.bin --dir "$1" >/dev/null 2>&1 || { echo 'Private release input unavailable'; exit 1; }
python3 tools/guest-build/validate.py "$1/eboot.bin" "$1/input.sha256"
