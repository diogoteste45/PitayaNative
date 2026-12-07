# Engine blockers — v0.1.4-dev

- **Loader:** plaintext SELF only; no decryption or DRM bypass. SCE relocation formats 3–9, additional relocation opcodes, TLS, multi-module linking and other executable variants are not implemented. Synthetic fixtures do not demonstrate retail compatibility.
- **Recompiler:** bounded CFG covers a single entry function with limited integer operations and direct branches. No full ARM/Thumb2, IT blocks, VFP/NEON, indirect dispatch, nested calls, mapped guest ABI, complete memory semantics or exception handling.
- **HLE:** prototype NID bindings and named unimplemented stubs exist, but no guest import linking, scheduling, full Vita return codes/timeouts, real sceIo descriptors, controller/touch ABI or guest-display integration. Stub logger is wired to engine log; no guest has called it yet.
- **Graphics:** real Vulkan diagnostic texture and pipeline cache; no GXM API translation, USSE decoding or GXP→SPIR-V translator. Custom Turnip driver loader is not present. GitHub-hosted x86_64 emulator cannot prove Adreno 610 physical performance. User reported previous triangle worked; no independent device log received.
- **Build/Play:** on-device compiler/linker not bundled. CI compiles synthetic guest only, no private commercial-dump workflow configured. Do not upload private game data to this public repository or CI. No game launch or game loop.
- **FSR / Frame Generation:** deferred until a guest render stream and synchronization exist. No dummy implementation or claims of improvement. Existing per-game preference editor is unchanged.
- **Licensing:** pinned dependencies keep upstream licenses; no Vita3K/Nativ engine incorporated; project license still undecided. Format facts and NID constants used as references.
- **CI:** earlier kernel test failed because synthetic create-semaphore call omitted the fifth argument; corrected in commit 5060c2f, desktop passed. Current run status must be checked on Actions.
