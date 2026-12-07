# Pitaya Native

[![Build](https://github.com/diogoteste45/PitayaNative/actions/workflows/build.yml/badge.svg)](https://github.com/diogoteste45/PitayaNative/actions/workflows/build.yml)
[![VitaSDK homebrew](https://github.com/diogoteste45/PitayaNative/actions/workflows/homebrew.yml/badge.svg)](https://github.com/diogoteste45/PitayaNative/actions/workflows/homebrew.yml)
[![ARM64 host](https://github.com/diogoteste45/PitayaNative/actions/workflows/arm64.yml/badge.svg)](https://github.com/diogoteste45/PitayaNative/actions/workflows/arm64.yml)

Experimental PS Vita static recompilation for Android ARM64, inspired by Peanuts Native.

**Development after v0.1.6-dev: expanded CPU/NEON, PCM audio HLE, texture conversion and experimental GXM sampled quad, diagnostic ZIP. No commercial game is playable.**

- Original launcher, SAF library, diagnostic ZIP with engine log, missing NIDs/instructions/USSE and Vulkan device details, per-game profile editor.
- Real VitaSDK assembly linked with SDK stub libraries, plaintext SELF → C++ AOT, guest memory, NID bridge, conservative CFG, explicit unsupported PC and coverage report.
- Tested integer/Thumb IT and FP/NEON subsets, native worker lifecycle and isolated stack, aligned memblocks, bounded synchronization and mapped filesystem APIs.
- Narrow GXP/USSE VMOV-to-SPIR-V translator; CTest and spirv-val; first actual guest indexed GXM draw passed Android x86_64 presentation. Texture conversion, sampler metadata and a narrow sampled SPIR-V path are under development; see STATUS for current quad test results. No general shader/3D support.
- SDK-only test menu: **Configurações → Desenvolvedor → Jogar homebrew de teste**. This is not a commercial game launcher.
- Native ARM64 Linux tests and ARM64 Android APK packaging are separate; no physical Adreno 610 test.
- Public tracked-input guard; reusable private library build templates in [tools/private-build](tools/private-build), not deployed.

## Downloads

[SDK homebrew build](https://github.com/diogoteste45/PitayaNative/actions/workflows/homebrew.yml) → PitayaNative-SDK-homebrew-debug (ARM64).
[Standard build](https://github.com/diogoteste45/PitayaNative/actions/workflows/build.yml) → PitayaNative-debug (without SDK guest).
[Latest fully verified SDK APK at this snapshot](https://github.com/diogoteste45/PitayaNative/actions/runs/47801722622/artifacts/16051871538). Use a completed successful run. The SDK test proves a bounded untextured GXM path, not full emulation or game compatibility.

[STATUS](docs/STATUS.md) · [BLOCKERS](docs/BLOCKERS.md) · [Private build](docs/PRIVATE_BUILD.md) · [Graphics](docs/GRAPHICS.md) · [USSE subset](docs/USSE.md)

No commercial executable, firmware, keys, saves or generated commercial code belongs in the public repository. Only original fixtures generated in CI. No decryption or DRM bypass. Dependencies retain upstream licenses; no project-wide license selected.

Created by [diogoteste45](https://github.com/diogoteste45). Independent of Sony Interactive Entertainment.
