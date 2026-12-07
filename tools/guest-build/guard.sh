#!/usr/bin/env bash
# Production only: no fixture flag or environment override.
set -euo pipefail
if ! python3 - "$GITHUB_EVENT_PATH" <<'PY'
import json,sys
with open(sys.argv[1]) as f: event=json.load(f)
sys.exit(0 if event.get("repository",{}).get("private") is True else 1)
PY
then echo 'Blocked: repository must be private at dispatch'; exit 1; fi
if ! visibility=$(gh api "repos/$GITHUB_REPOSITORY" --jq '.private' 2>/dev/null) || [[ "$visibility" != true ]]; then
  echo 'Blocked: live repository privacy not confirmed'; exit 1
fi
python3 tools/check_public_inputs.py
