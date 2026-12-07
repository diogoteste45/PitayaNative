# Pitaya Native

[![Build](https://github.com/diogoteste45/PitayaNative/actions/workflows/build.yml/badge.svg)](https://github.com/diogoteste45/PitayaNative/actions/workflows/build.yml)
[![VitaSDK homebrew](https://github.com/diogoteste45/PitayaNative/actions/workflows/homebrew.yml/badge.svg)](https://github.com/diogoteste45/PitayaNative/actions/workflows/homebrew.yml)
[![ARM64 host](https://github.com/diogoteste45/PitayaNative/actions/workflows/arm64.yml/badge.svg)](https://github.com/diogoteste45/PitayaNative/actions/workflows/arm64.yml)

Experimental PS Vita static recompilation for Android ARM64, inspired by Peanuts Native.

**Development after v0.1.6-dev: expanded CPU/NEON, independent SDK ABI/file fixture, textured quad, rotating depth-tested cube fixture, PVRTC1 decoding, persistent shader cache, EASU/RCAS compute for final SceDisplay frames, optional Vulkan driver import, expanded diagnostic ZIP and original multi-file C stress fixture. No commercial game is playable.**

- Original launcher, SAF library, diagnostic ZIP with engine log, missing NIDs/instructions/USSE and Vulkan device details, per-game profile editor.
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
[Fully verified SDK APK, e921e8c](https://github.com/diogoteste45/PitayaNative/actions/runs/47819775948/artifacts/16059058637). All three workflows completed successfully, including 21 SDK Android emulator tests, AAudio drain, FSR reference and offscreen GXM, driver fallback and native diagnostic export. See STATUS for newer validation; these are original homebrew fixtures, not full emulation or game compatibility.

[STATUS](docs/STATUS.md) · [BLOCKERS](docs/BLOCKERS.md) · [Same-repo private game build](docs/GAME_BUILD.md) · [Graphics](docs/GRAPHICS.md) · [USSE subset](docs/USSE.md) · [Research](docs/RESEARCH.md) · [References](docs/REFERENCES.md) · [Performance](docs/PERF.md)

No commercial executable, firmware, keys, saves or generated commercial code belongs in Git, public or private. The owner's already-decrypted executable may be supplied only as a release asset after making the repository private. Only original fixtures generated in CI. No decryption or DRM bypass. Dependencies retain upstream licenses; no project-wide license selected.

Created by [diogoteste45](https://github.com/diogoteste45). Independent of Sony Interactive Entertainment.
