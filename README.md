# Pitaya Native

[![Build](https://github.com/diogoteste45/PitayaNative/actions/workflows/build.yml/badge.svg)](https://github.com/diogoteste45/PitayaNative/actions/workflows/build.yml)

Experimental PS Vita static recompilation for Android ARM64, inspired by the Peanuts Native workflow.

**v0.1.4-dev: native engine prototype. No commercial Vita game is playable.**

The existing Pitaya launcher and motion design are preserved. It imports VPK/dumps locally, reads metadata, and invokes the new `libpitaya_engine.so` over JNI. Engine logs can be viewed or exported from Developer settings.

## Engine implementation

- Plain ARM ELF32 and initial Vita SCE/explicitly plaintext SELF loader, segment/BSS mapping, limited relocations, bounded NID table inspection.
- Capstone-based bounded control-flow C++ generation for a limited integer ARM/Thumb subset, flags and checked guest memory. CI compiles and executes synthetic generated C++.
- Prototype HLE primitives/NID dispatch, named diagnostics, not complete Vita ABI or guest linkage.
- Vulkan sampled-texture triangle diagnostic with persisted pipeline cache; GXP header/instruction/parameter parser, not a shader translator.
- CI cross-compiles a synthetic ARM ELF fixture into a bundled native Android shared library and invokes it through the engine. The app's game preparation still generates C++ only.
- Existing game library, SAF folder scan, game profiles and controls editor; no game execution.

## Downloads and validation

Open [GitHub Actions](https://github.com/diogoteste45/PitayaNative/actions/workflows/build.yml) and select a successful Android job's `PitayaNative-debug` artifact. Tagged releases, when published, are under [Releases](https://github.com/diogoteste45/PitayaNative/releases).

Desktop tests exercise synthetic inputs; Android packaging and hosted x86_64 emulator tests verify integration. See [STATUS](docs/STATUS.md), [BLOCKERS](docs/BLOCKERS.md), [guest build boundary](docs/BUILD_GUEST.md) and [graphics](docs/GRAPHICS.md). Real ARM64/Adreno 610 game compatibility, Turnip, full ISA/HLE/GXM, on-device compilation, FSR and frame generation remain incomplete.

No commercial games, firmware, keys, protected executables or commercial generated code are distributed. Users provide legally obtained plaintext input. No decryption or DRM bypass is implemented. Dependencies retain their licenses; no project-wide license selected yet.

Created by [diogoteste45](https://github.com/diogoteste45). Inspired by Peanuts Native. Vita3K is a reference-only submodule, not linked. Independent of Sony Interactive Entertainment.
