# Pitaya Native

[![Build](https://github.com/diogoteste45/PitayaNative/actions/workflows/build.yml/badge.svg)](https://github.com/diogoteste45/PitayaNative/actions/workflows/build.yml)

Experimental PS Vita static recompilation for Android ARM64, inspired by the Peanuts Native workflow.

**Status: development prototype. No PS Vita game is playable.** This repository contains a small original recompiler and runtime, not a port of the full Nativ or Vita3K engine.

## Implemented in source

- CMake desktop/Android modules and pinned Capstone, fmt and cxxopts submodules. Vita3K is reference-only.
- Plain little-endian ARM ELF32 loader and Capstone decoding; limited unconditional leaf-function C++ generation for MOV, ADD, SUB, NOP and BX LR, with explicit unsupported-instruction errors.
- Host-side memory, semaphores, events, restricted file reads and NID dispatch primitives (not Vita ABI-compatible HLE).
- Android Vulkan triangle diagnostic with a real swapchain, shaders compiled to SPIR-V, graphics pipeline and in-memory pipeline cache.
- Original Pitaya-branded Kotlin launcher with game icons and PARAM.SFO title/ID, search and filters, patterned welcome/setup, left settings drawer and persistent SAF library folders, VPK/folder import via SAF, JNI source generation, per-game detail sheet, exportable launcher logs and GameActivity graphics diagnostic.
- Per-game JSON profiles and draggable controller-layout preview. These preferences do not yet affect guest execution.
- GitHub Actions desktop tests, ARM64 debug APK build, x86_64 emulator import/launcher tests and tagged-release workflow.

Features listed here describe source code; check the specific Actions run for build/test status. A green desktop build does not verify Android device rendering.

## Downloads

Open [GitHub Actions](https://github.com/diogoteste45/PitayaNative/actions/workflows/build.yml) and select a successful Android job's `PitayaNative-debug` artifact. Tagged releases, when published, are under [Releases](https://github.com/diogoteste45/PitayaNative/releases).

## Not implemented

- Full ARMv7/Thumb-2, VFP/NEON, control flow, guest memory/flags, Vita relocations and SELF containers.
- Vita module/import metadata, real SCE NID bindings and kernel/system ABI.
- On-device C++ compiler/linker and loading generated ARM64 code.
- GXP/USSE-to-SPIR-V translation, real GXM, persistent shader cache and custom Turnip loading.
- Guest touch/gamepad input, live FPS/CPU/GPU counters, FSR 1.0, frame generation, and applied Adreno performance profiles.
- Physical Adreno 610 render, installation and game testing.

See [blockers](docs/BLOCKERS.md), [recompiler](docs/RECOMPILER.md), [HLE](docs/HLE.md), [graphics](docs/GRAPHICS.md), [launcher](docs/LAUNCHER.md), [performance](docs/PERFORMANCE.md) and [testing](docs/TESTING.md).

## Legal and attribution

No commercial games, firmware, keys, protected executables or commercial generated code are distributed. Users provide their own legally obtained plaintext game inputs. No encryption or DRM bypass is implemented. Dependency licenses remain in their respective repositories. No project-wide license has been chosen yet.

Created by [diogoteste45](https://github.com/diogoteste45). Inspired by Peanuts Native. Project Nativ/Nativ-SP and Vita3K are references only; their code has not been incorporated into this prototype. Pitaya Native is independent of Sony Interactive Entertainment.
