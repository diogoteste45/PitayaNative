# Pitaya Native

PR #6 adds checked PRX2 data imports to matching guest exports, a local stack guard, separated import accounting and initializer/fault diagnostics. Unsupported C++ objects remain explicit blockers.

PR #7 adds precise numeric export validation, partial link audit, conservative provider selection and dependency scheduling. Invalid unused exports are unavailable; requested invalid or ambiguous providers still reject. The report distinguishes group linking from actual guest execution.

Local module discovery, duplicate identity and provider ordering are documented in [LINK_POLICY.md](docs/LINK_POLICY.md). Local diagnostic metadata stays on the user's device until exported; public CI uses synthetic inputs only.

ScePerf capture data, audited per-module imports, initializer telemetry and runtime main-image byte reach are implemented in PR #9; physical group startup is not yet verified.

### Local boot and diagnostics (0.1.9-dev follow-up)

The public APK can attempt an imported plaintext ARM/Thumb guest without a per-game APK. Import creates a static compatibility report; **Iniciar** links modules and attempts initialization with the bounded interpreter and HLE. TLS exports with validated template offsets are retained and per-thread templates initialized; cross-module TLS import relocations are still unsupported. On rejection, the library shows the reason and the diagnostic ZIP retains available static evidence. Export runs a headless Vulkan 1.0 triangle/readback using the system driver; counters and timings refer only to measured diagnostic frames, never assumed game FPS. The report also includes public firmware 3.60 NID labels, primary-image CFG coverage with and without conservative data-table seeds, per-shader context rejection categories, and bounded local asset-header counts. The game is not claimed playable.

[![Build](https://github.com/diogoteste45/PitayaNative/actions/workflows/build.yml/badge.svg)](https://github.com/diogoteste45/PitayaNative/actions/workflows/build.yml)
[![VitaSDK homebrew](https://github.com/diogoteste45/PitayaNative/actions/workflows/homebrew.yml/badge.svg)](https://github.com/diogoteste45/PitayaNative/actions/workflows/homebrew.yml)
[![ARM64 host](https://github.com/diogoteste45/PitayaNative/actions/workflows/arm64.yml/badge.svg)](https://github.com/diogoteste45/PitayaNative/actions/workflows/arm64.yml)

Experimental PS Vita static recompilation for Android ARM64, inspired by Peanuts Native.

**Development after v0.1.6-dev: expanded CPU/NEON, independent SDK ABI/file fixture, textured quad, rotating depth-tested cube fixture, PVRTC1 decoding, persistent shader cache, EASU/RCAS compute for final SceDisplay frames, optional Vulkan driver import, expanded diagnostic ZIP and original multi-file C stress fixture. No commercial game is playable.**

- Original launcher with persisted read-only SAF folder reference, SFO title/ID metadata and bounded executable-only analysis staging (no data/ copy for folder imports). Native guest file mount supports app0:/ and title-specific ux0:/app/ with case-insensitive lookup; SAF open/read/seek, metadata stat and directory listing probe remains experimental. VPK imports still copy locally.
- Diagnostic ZIP with engine log, missing NIDs/instructions/USSE and Vulkan device details, per-game profile editor.
- Real VitaSDK assembly linked with SDK stub libraries, plaintext SELF → C++ AOT, guest memory, NID bridge, conservative CFG, explicit unsupported PC and coverage report.
- Tested integer/Thumb IT and FP/NEON subsets, native worker lifecycle and isolated stack, aligned memblocks, bounded synchronization and mapped filesystem APIs.
- Narrow GXP/USSE VMOV-to-SPIR-V translator; CTest and spirv-val; first actual guest indexed GXM draw passed Android x86_64 presentation. Texture conversion, sampler metadata and a narrow sampled SPIR-V path are under development; see STATUS for current quad test results. The original matrix/UV GXP profile and twelve guest uniform updates drive a depth-tested rotating cube. Android emulator tests verify first-frame depth and a second distinct GPU readback. PVRTC1 2/4bpp pixel fixtures pass native CTest. The input diagnostic reacts to one button and touch, exercising a three-slot staging ring; general rendering/continuous guest execution remain incomplete.
- SDK-only test menu: **Configurações → Desenvolvedor → Jogar homebrew de teste**. This is not a commercial game launcher.
- Experimental FSR 1.0: independent scalar EASU and RCAS Vulkan compute, 2x SceDisplay framebuffer diagnostic; per-game switch defaults off and can be tested from the profile dialog. The GXM offscreen route also runs EASU and RCAS after drawing the original textured quad; Android instrumentation verifies final pixel quadrants. An independent scalar reference script checks both horizontal phases of the SceDisplay reference in desktop CI. No general multi-draw renderer or real-game launch. The two-color reference comparison passed with 0 RGBA8 levels of maximum error (limit 2) in the Android emulator, not a full AMD conformance test.
- Optional trusted Vulkan driver file import with isolated instance/device dispatch and fallback to system Vulkan on initialization exceptions. Invalid-driver fallback passed the standard Android instrumentation; a working custom Turnip binary has not been verified on physical hardware.
- Diagnostics include engine commit/version, loaded-module history, latest 200 HLE calls, Vulkan properties and measured CPU-side render counters. Compact SCE relocation formats 3–9 have original positive and rejection fixtures. Multi-file C media/thread fixture passes VitaSDK host CTest.
- Native ARM64 Linux tests and ARM64 Android APK packaging are separate; no physical Adreno 610 test.
- Same-repository private-only manual ingest, compatibility report and ARM64 guest library workflows. Read [GAME_BUILD](docs/GAME_BUILD.md) before uploading anything. Public CI uses only original synthetic inputs and rejects public production runs and tracked game binaries.
- Static compatibility report (reachable instruction counts, NID classifications, USSE opcode-class counts), single-module TLS initialization and bounded guest watchdog/fault diagnostics. General game execution and native crash isolation remain incomplete.

## Downloads

[SDK homebrew build](https://github.com/diogoteste45/PitayaNative/actions/workflows/homebrew.yml) → PitayaNative-SDK-homebrew-debug (ARM64).
[Standard build](https://github.com/diogoteste45/PitayaNative/actions/workflows/build.yml) → PitayaNative-debug (without SDK guest).
[Fully verified SDK APK, 624e128](https://github.com/diogoteste45/PitayaNative/actions/runs/47857189164/artifacts/16075439319). All nine required jobs on that revision passed, including native ARM64, SDK Android emulator, synthetic pipeline and MLS coverage comparison. This verified APK predates the newer SAF mount changes. See STATUS for newer validation; these are original homebrew fixtures, not full emulation or game compatibility.

[STATUS](docs/STATUS.md) · [BLOCKERS](docs/BLOCKERS.md) · [Same-repo private game build](docs/GAME_BUILD.md) · [Graphics](docs/GRAPHICS.md) · [USSE subset](docs/USSE.md) · [Research](docs/RESEARCH.md) · [References](docs/REFERENCES.md) · [Performance](docs/PERF.md)

No commercial executable, firmware, keys, saves or generated commercial code belongs in Git, public or private. The owner's already-decrypted executable may be supplied only as a release asset after making the repository private. Only original fixtures generated in CI. No decryption or DRM bypass. Dependencies retain upstream licenses; no project-wide license selected.

Created by [diogoteste45](https://github.com/diogoteste45). Independent of Sony Interactive Entertainment.

Folder and module analysis does not unlock or decrypt files. A `sce_pfs` directory only indicates metadata is present; all game files must already be accessible as plaintext. Optional `.suprx` release assets are bounded and private-only. No full commercial runtime or dynamic module initialization.

### Current measured baseline (PR29)
Independent local Shovel Knight default executable audit using CI artifact 16264914976: 60/74 embedded GXP translated, 16/16 secondary prepared and 24/24 dependent samples decoded. All seven module starts complete, but the default executable stops at a third-party loader request; zero game frames. Static CFG reach is 1.25%, not runtime coverage. See [STATUS](docs/STATUS.md) and [BLOCKERS](docs/BLOCKERS.md) for exact scope and limitations. The live secondary SA push ABI changes are pending new CI and local corpus validation.

Measured after the live secondary register ABI change: **64/74 embedded shaders translated (86.5%)** using the exact CI host artifact 16268291207 and local default executable. The runtime still stops at the same loader request. New offset-vertex profile and host Vulkan pixel tests are under CI validation; no game playability or device performance claim.

PR32 host artifact 16269716943 translated 66/74 embedded GXP in the same local game input. Runtime remains at the unresolved dynamic module request (74 bytes, no frames). The module request diagnostic now inspects app-relative ELF/SELF metadata and all six arguments without loading the module; see STATUS and LINK_POLICY. New diagnostics require CI validation.

The original incremental module-link regression tests exercise a detached candidate plan with preserved live bindings and bounded TLS metadata. Dynamic activation is not implemented; see docs/BLOCKERS.md and docs/LINK_POLICY.md. The last real corpus census was 74/74 translated shaders, 74 main runtime bytes and zero frames (PR34).

PR35/36 have passed their ten required CI jobs and were merged. PR36 independently reproduces 74/74 translated embedded shaders and 74 executed main bytes, zero game frames. The guest ordinary module load/start and stop/unload candidate is under validation; it does not implement the external loader requested by the default executable.

PR37 passed all ten required CI jobs and merged; ordinary guest load-start and stop-unload are validated on original ARM fixtures. [Validated standard APK (45ac078)](https://github.com/diogoteste45/PitayaNative/actions/runs/48289231127/artifacts/16274937905). The same local game input still reaches only 74 main bytes and zero frames; 74/74 embedded shaders translate statically. Registry queries and separate lifecycle APIs are the next candidate, not yet CI-validated.
