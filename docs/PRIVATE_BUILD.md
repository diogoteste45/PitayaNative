# Private guest build (template, not provisioned)

The public repository must never contain a commercial executable, saves, keys or generated code from a commercial title. No private input was uploaded during this round.

The connected GitHub integration cannot create a repository, and `diogoteste45/PitayaNative-Private` returned 404. The templates under [tools/private-build](../tools/private-build/) are intentionally NOT active public workflows.

1. In GitHub on your phone, create a **private** repository named `PitayaNative-Private`. Do not use a public fork. Verify visibility.
2. Copy the two workflow templates to `.github/workflows/ingest.yml` and `.github/workflows/recompile.yml` in that private repo. Both fail closed unless the caller repository is private.
3. GitHub's UI does not provide a general manual upload to Actions artifacts. Upload your legally obtained plaintext `eboot.bin` as an asset on a release in the private repository only. Run Private input ingestion and enter the release tag. It creates a private artifact called `private-input` with seven-day retention. Remove the release asset when no longer needed.
4. Run Private guest AOT in the same private repo. Enter the ingestion run ID and an immutable 40-character public engine commit SHA. The workflow can also be invoked via `workflow_call` inside that private repo.
5. The workflow recompiles the input and, if supported, builds an ARM64 library. Only `private-guest-arm64` is uploaded (seven days); no private generated source or diagnostics. If recompilation fails it stops explicitly. No commercial title has been verified, and the launcher cannot yet run arbitrary returned libraries.

The templates are not validated in a private repo. No keys/firmware are required or accepted. This is not a decryption workflow. Never make the private repo public while assets, runs or artifacts remain there. A private repo does not mean no access by its collaborators or the hosting service.
