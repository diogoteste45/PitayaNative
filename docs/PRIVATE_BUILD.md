# Private guest AOT build (copy-ready template, not provisioned)

Never upload a commercial executable, generated commercial code, saves, keys or firmware to the public repo. Only original test fixtures generated in CI are public. No commercial data was used.

## On the phone (GitHub website)

1. Create **diogoteste45/PitayaNative-Private**, visibility **Private**, not a public fork.
2. Copy [ingest.yml](../tools/private-build/ingest.yml) and [recompile.yml](../tools/private-build/recompile.yml) into that repository's `.github/workflows/` directory. Commit them on its default branch.
3. In that private repo only, create a release with tag `assets-v1` and attach your own already-decrypted `eboot.bin`. No keys. GitHub Actions has no general manual artifact upload in the browser; this private release asset is the manual ingestion route.
4. Actions → **Private input ingestion** → Run workflow → release tag `assets-v1`. Copy the successful run ID. The workflow creates the private `private-input` artifact (7 days); remove the release asset if no longer needed.
5. Actions → **Private guest AOT** → Run workflow → paste ingestion run ID and a verified immutable 40-character SHA from public PitayaNative. Download `private-guest-arm64` from the successful private run (library + SHA256SUMS, seven days).

No additional personal access token is needed by these templates: the workflows use the private repository's automatic GITHUB_TOKEN with scoped permissions. Keep the default branch private.

Both workflows check repository privacy before accepting input. Recompile checks the ingestion workflow and success in the same repository; it supports `workflow_call` and manual dispatch. The source checkout is pinned, credentials are not persisted, guest compilation output is redirected to temporary files, and only the resulting ARM64 library and checksum are uploaded. Failures stop explicitly, with no guest diagnostics uploaded. Keep collaborators limited; private hosting is not end-to-end encryption.

**Limits:** this is a library build, not a playable commercial APK. No private repo was created or tested here. Arbitrary .so loading, entitlement, signing and game lifecycle are not implemented. Do not make the private repo public with any input, artifact or history still present.

## Public-tree guard

`tools/check_public_inputs.py` runs before CI builds and tests common denied file names, extensions, magic bytes and oversized tracked blobs, without exposing rejected paths. It checks the tracked checkout, not all Git history, and cannot identify every copyrighted payload. It does not replace review or delete previously exposed content.
