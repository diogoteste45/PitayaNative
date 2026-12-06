# Pitaya Native

**PS Vita static recompilation for Android ARM64.**

Pitaya Native is an experimental open-source project inspired by the workflow of Peanuts Native. Its goal is to let users import their own PS Vita games, recompile compatible titles locally on Android, and launch them from a unified game library.

> **Development status:** Initial planning. No playable games, working recompiler or APK have been released yet.

## Project goals

- Android game library with local game import and per-title compatibility profiles.
- Ahead-of-time recompilation of ARMv7/Thumb guest code for AArch64.
- Shared PS Vita runtime for system services, memory, threads, audio and input.
- GXM graphics translation to Vulkan, with optional compatible Turnip drivers.
- On-device compilation, persistent caches and resumable builds without requiring a PC.
- Configurable touch controls, gamepad support, internal resolution and performance overlay.
- Optional FSR 1.0 and frame generation after the core runtime is functional.

## Initial target

| Component | Target |
| --- | --- |
| Platform | Android ARM64 |
| Reference device | Snapdragon 685 / Adreno 610 |
| Graphics API | Vulkan, subject to device capabilities |
| Guest architecture | ARMv7-A / Thumb-2 |
| Host architecture | AArch64 |
| Build automation | GitHub Actions |

## Architecture (planned)

```text
Android launcher
  -> User-owned game import and compatibility checks
  -> Per-game analysis and static recompilation
  -> On-device AArch64 compilation and cache
  -> Shared runtime + graphics backend
  -> Game execution
```

Static recompilation alone is not sufficient to run arbitrary Vita games. System APIs, shader translation, dynamic code and per-game behavior must be supported and tested. Unsupported features should report actionable errors rather than silently claim success.

## Roadmap

- [ ] Audit candidate upstream recompilers (including Nativ-SP) and their licenses.
- [ ] Create Android launcher and reproducible GitHub Actions APK build.
- [ ] Implement local game import and metadata validation.
- [ ] Bring up ARMv7/Thumb recompilation and AArch64 build pipeline using synthetic tests.
- [ ] Integrate runtime services and Vulkan graphics.
- [ ] Validate a legal homebrew test application on Android.
- [ ] Establish a per-title compatibility database with reproducible tests.
- [ ] Optimize CPU/GPU usage for low-end Adreno devices.
- [ ] Add optional upscaling and frame generation.

## Build and downloads

No build instructions or APKs are available yet. This section will be updated once a reproducible build is established.

## Legal and licensing

This project does not distribute games, firmware, keys, proprietary executables, or code generated from commercial game binaries. Users must provide their own legally obtained inputs. Upstream licenses and attribution must be preserved; the repository license will be selected after the dependency audit.

Pitaya Native is an independent project and is not affiliated with Sony Interactive Entertainment.

## Credits

Created by [diogoteste45](https://github.com/diogoteste45). The workflow is inspired by Peanuts Native; upstream components have not yet been integrated.
