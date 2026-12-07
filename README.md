# Pitaya Native

[![Build](https://github.com/diogoteste45/PitayaNative/actions/workflows/build.yml/badge.svg)](https://github.com/diogoteste45/PitayaNative/actions/workflows/build.yml)
[![VitaSDK homebrew](https://github.com/diogoteste45/PitayaNative/actions/workflows/homebrew.yml/badge.svg)](https://github.com/diogoteste45/PitayaNative/actions/workflows/homebrew.yml)

Experimental PS Vita static recompilation for Android ARM64, inspired by Peanuts Native.

**v0.1.5-dev: first real VitaSDK homebrew CPU/HLE/framebuffer milestone. No commercial game is playable.**

- Original launcher and animations, SAF VPK/dump library and exportable engine logs.
- Real VitaSDK assembly test compiled with official SDK stub libraries, transformed into plaintext SELF, loaded and statically recompiled into C++. Desktop CI asserts real HLE calls, successful exit and guest-produced 480x272 RGBA pixels.
- Native engine library, AAPCS NID bridge, bounded ARM/Thumb dispatcher, mapped guest image and stack.
- Read-only HLE file descriptors, semaphore primitives, delay/system time and SceDisplay capture.
- SDK-specific workflow cross-compiles the same generated guest into an Android library and includes a play diagnostic under Developer. The Android x86_64 instrumentation test passed, presenting guest pixels via Vulkan, not GXM/USSE shader translation. [Verified run](https://github.com/diogoteste45/PitayaNative/actions/runs/47789611156).
- GXM rendering ABI, full ISA/HLE, arbitrary game build/launch, FSR, FG and custom Turnip remain incomplete.

## Downloads

[Standard build](https://github.com/diogoteste45/PitayaNative/actions/workflows/build.yml) → PitayaNative-debug.
[SDK test build](https://github.com/diogoteste45/PitayaNative/actions/workflows/homebrew.yml) → PitayaNative-SDK-homebrew-debug when Android job succeeds.
A green x86_64 emulator run is not proof of physical ARM64 execution.

See [STATUS](docs/STATUS.md), [BLOCKERS](docs/BLOCKERS.md), [private build](docs/PRIVATE_BUILD.md) and [graphics](docs/GRAPHICS.md).

No commercial executable, firmware, keys, saves or generated commercial code belongs in the public repository. Users supply legally obtained plaintext input. No decryption or DRM bypass. Dependencies retain upstream licenses; no project-wide license selected.

Created by [diogoteste45](https://github.com/diogoteste45). Vita3K reference only, not linked. Independent of Sony Interactive Entertainment.
