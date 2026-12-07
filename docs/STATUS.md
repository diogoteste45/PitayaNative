# Pitaya Native — engine development after v0.1.6-dev

No commercial game has been run. Native Linux ARM64 CTest, Android ARM64 packaging and x86_64 emulator tests are separate evidence. No physical Adreno 610 test or FPS claims.

## Verified evidence

- [Build 47801722697](https://github.com/diogoteste45/PitayaNative/actions/runs/47801722697): desktop/SPIR-V validation, Android build and emulator green, commit 9d4210ea.
- [SDK 47801722622](https://github.com/diogoteste45/PitayaNative/actions/runs/47801722622): SDK AOT and four SDK tests (combined, display, GXM, audio) plus import fixture green. Android packaging and 11 emulator tests green. [ARM64 APK](https://github.com/diogoteste45/PitayaNative/actions/runs/47801722622/artifacts/16051871538).
- [ARM64 47800975424](https://github.com/diogoteste45/PitayaNative/actions/runs/47800975424): 19/19 native CTests green. [ARM64 47802707546](https://github.com/diogoteste45/PitayaNative/actions/runs/47802707546): later heap and touch tests green.
- [Quad experimental SDK 47803067778](https://github.com/diogoteste45/PitayaNative/actions/runs/47803067778): genuine GXP produced by pinned open-shacccg IR backend, SDK SELF linked and recompiled, four of five SDK CTests green. Quad failed at GXP interface bounds. Fix 900ae6b3 permits v1.4 interface at 0x98; [retest 47803379099](https://github.com/diogoteste45/PitayaNative/actions/runs/47803379099) passed all five SDK host modes and import test, including real captured quad geometry/guest texels. Android GPU readback still pending at snapshot.

## A–F ledger (requested 14 items)

| Step | Status | Evidence and remaining scope |
|---|---|---|
| 1 GXM textures | Partial | Linear, Morton swizzled, 32x32 tiled conversion and format tests; U8/R8, RGB565, RGBA8, scalar F16/F32 decode. Texture init/binding, nearest/linear and wrap state, RGBA8 sampled draw path implemented. Cube, mipmaps, PVRTC missing. SDK quad capture/guest texel comparison green; actual GPU readback test pending at snapshot. |
| 2 3D | Not implemented | One scene/indexed draw/context only. No depth/stencil, blending, dynamic raster state, multi-stream, uniform matrix execution or offscreen render targets. No rotating cube. |
| 3 USSE | Partial | VMOV, literal F16 color, bounded UV passthrough and non-dependent sampler query profiles; validated SPIR-V and rejection tests. Bounded failed shader dumps. General float ALU, comparisons, select, loops and uniform lowering missing. |
| 4 performance | Partial | Existing UUID-checked Vulkan pipeline cache, current staging and descriptor setup. No new persistent translated SPIR-V cache, async transfer ring, measured barrier optimization, or device performance result. |
| 5 audio | Partial | MAIN PCM16 48 kHz mono/stereo, AAudio blocking output/drain on Android, explicit errors. Host SDK sine sample comparison passed; host sink is not audio playback. Resampling/mixing, guest clock integration and real Android playback verification missing. |
| 6 input | Partial | Controller snapshot and analog fields; front/rear 0x90-byte touch snapshot/sampling tested in native CTest. No live Android touch routing, blocking touch read, per-game input mapping into a running guest or complete triggers. |
| 7 coverage | Partial | ADC/SBC, limited logical operations, SSAT/USAT, VEXT/VZIP added and SDK assertions green. Original fixture now has five modes including audio/quad; not a broad game corpus. 95% goal not demonstrated. Failure reports preserved in CI. |
| 8 kernel | Partial | Existing real threads, mutex/semaphore, new eventflag AND/OR, clear modes, timeout/delete wakeups. Native tests green. Full priority scheduling, lwmutex, condvar, MsgPipe, timers, LoadStartModule missing. |
| 9 libc/modules | Partial | Existing memcpy/memset/RTC, guest malloc/calloc/free, memmove/memcmp, strcmp/strncmp/strcpy tested. printf/strto*/libm and AppUtil lifecycle not implemented; net/sysmodule unsupported named stubs. |
| 10 play | Partial | Bundled SDK modes only, guest PC/last NID logged; not general game loading, continuous frames, pause/resume or crash UI. |
| 11 ZIP | Working for tested subset | Launcher SAF export includes engine.log, missing-nids.txt, unsupported-instructions.txt, unsupported-usse.txt, device-vulkan.txt. Android instrumentation passed in 47801722622; actual user phone not tested. |
| 12 FSR/FG/Turnip | Not implemented | No final offscreen compute graph or continuous frame stream. System Vulkan only; no custom driver loader. |
| 13 private build | Template/guard verified | Copy-ready private workflows and instructions; public guard self-test passed in CI. Owner private repo not created or exercised. |
| 14 final validation | Partial | Latest fully green SDK APK above; experimental quad revision still undergoing tests at snapshot. |

## Measured coverage and missing frequencies

[Green SDK report](https://github.com/diogoteste45/PitayaNative/actions/runs/47801722622/artifacts/16051596601): **441 decoded instructions, 1764/3212 executable bytes = 54.92%**; one intentionally missing synthetic NID 0xDEADBEEF, zero unsupported CPU instructions observed in successful logs. The expanded quad SELF was recompiled in [47802847990](https://github.com/diogoteste45/PitayaNative/actions/runs/47802847990/artifacts/16051762123): **618 decoded instructions, 2472/3996 executable bytes = 61.86%**, initial quad test failed; the same coverage and all five SDK host modes subsequently passed in 47803379099. Byte coverage includes stubs, literal data and padding in the denominator; neither figure is ISA coverage or 95% title compatibility. Failed previous CPU runs observed VEXT.64 alias; fixed by byte-width scaling in b60c67f7. No observed retail frequency; no commercial inputs. USSE word frequencies are counted only from observed failures, not invented for untested opcodes.

See [BLOCKERS](BLOCKERS.md) for attempts, [PRIVATE_BUILD](PRIVATE_BUILD.md) for phone setup. Earlier untextured GXM validation and native thread tests remain available in repository history.
