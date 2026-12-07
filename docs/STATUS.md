# Pitaya Native — engine status, 2026-12-07

No commercial game has been run. Native Linux ARM64 CTest, Android ARM64 packaging and x86_64 emulator execution are separate evidence. No physical Adreno 610 test or FPS claim.

## Evidence

- Baseline 5616246d: [SDK](https://github.com/diogoteste45/PitayaNative/actions/runs/47803872752), [Build](https://github.com/diogoteste45/PitayaNative/actions/runs/47803872893), [ARM64](https://github.com/diogoteste45/PitayaNative/actions/runs/47803873055) green. Twelve Android instrumentation tests including textured quad GPU readback and diagnostic ZIP. [SDK APK](https://github.com/diogoteste45/PitayaNative/actions/runs/47803872752/artifacts/16052698153).
- 17959ce9: [SDK](https://github.com/diogoteste45/PitayaNative/actions/runs/47806173091), [Build](https://github.com/diogoteste45/PitayaNative/actions/runs/47806173114), [ARM64](https://github.com/diogoteste45/PitayaNative/actions/runs/47806173115) green. [Fully verified SDK APK](https://github.com/diogoteste45/PitayaNative/actions/runs/47806173091/artifacts/16054306427) (before cube/cache work).
- 08380dc6: [SDK host](https://github.com/diogoteste45/PitayaNative/actions/runs/47807832570) seven SDK CTests + one import test green; [native ARM64](https://github.com/diogoteste45/PitayaNative/actions/runs/47807832458) green after savedata test setup correction. [Coverage](https://github.com/diogoteste45/PitayaNative/actions/runs/47807832570/artifacts/16053368355).
- 713bd4b1: [native ARM64](https://github.com/diogoteste45/PitayaNative/actions/runs/47808047464) 20/20 green including persistent shader cache, corruption fallback and changed shader keys. [SDK host](https://github.com/diogoteste45/PitayaNative/actions/runs/47808047467) seven SDK modes + import test green; Android packaging and emulator not yet confirmed at this snapshot. [Coverage](https://github.com/diogoteste45/PitayaNative/actions/runs/47808047467/artifacts/16054446521). [Failure/HLE frequency report](https://github.com/diogoteste45/PitayaNative/actions/runs/47808047467/artifacts/16052998931).

## A–H ledger

| Step | State | What actually works / what remains |
|---|---|---|
| A CPU | Fixture target met; general CPU partial | CBZ/CBNZ, RSB, CMN, bounded indexed memory operands added. Original assembly includes FP/NEON and thread tests; independent VitaSDK C ABI/file fixture executes. Each original fixture is gated at 95% independent instruction census. No general game/ISA/dynamic coverage claim. |
| B loader | Partial | PT_LOAD bounds/alignment and TLS template metadata validated. Existing plaintext loader; compact SCE relocation encodings 3–9, per-module TLS linking and multi-module reloc/link lifecycle not complete. |
| C HLE | Partial | Guest-width strtol/strtoul, thread errno, realloc, strncpy, strchr/rchr and savedata file confinement tested. Original synchronization, audio, RTC, input and memory tests retained. Unknown NIDs logged, but complete kernel/libm/AppUtil/sysmodule lifecycle, true live input and other services are absent. |
| D GXM | Partial | Quad GPU readback on baseline Android emulator. New static indexed cube (24 vertices, 36 indices) and bounded DF32 depth state captured in native SDK test. Real Vulkan depth attachment/compare/write and cube GPU pixel assertion added; Android cube execution pending at snapshot. One scene/draw/context, limited VMOV/texture shaders and single RGBA8 sampled upload; no stencil/blend/cull/dynamic viewport, multiple streams, general uniforms, rotating cube, PVRTC, mipmaps or full display queue. |
| E performance | Partial | Existing device-UUID-checked Vulkan pipeline cache; new versioned persistent app-private translated SPIR-V cache (64 slots, full keys and corruption fallback), ARM64 unit test green. Async transfer ring, barrier tuning and device timing remain. |
| F FSR/FG/Turnip | Not implemented | No continuous offscreen render graph, complete EASU/RCAS, frame generation or custom ICD loader. No placeholder advertised as working. |
| G private build | Template ready | Phone instructions, private workflow templates and tracked-tree guard; no private repo provisioned/tested, no commercial executable used. |
| H delivery | Partial | Public code pushed, research/reference docs and reports updated. New Android cube/cache CI completion must be checked; use only a fully green run as verified APK. |

## Coverage — independent denominator

| Original fixture | Decoded instructions / SDK objdump instruction rows | Raw executable bytes |
|---|---:|---:|
| Assembly, six modes | 678/679 (99.85%) | 2692/4332 (62.14%) |
| Independent C ABI/file program | 137/138 (99.28%) | 548/1308 (41.90%) |
| Combined | 815/817 (99.76%) | 3240/5640 (57.45%) |

The oracle disassembles the original ELF with VitaSDK objdump; counts instruction address+width, excludes import stub sections and explicit data directives, reports unmatched and unexpected locations, and fails CI below 95% or for unexpected decoded locations. The previous 61.86% was raw segment-byte coverage, not the same denominator. Raw bytes include literal pools, padding and stubs. Static instruction coverage does not establish runtime path, ISA or retail title compatibility.

Observed HLE call counts from SDK modes: sceGxmShaderPatcherRegisterProgram and sceGxmSyncObjectCreate 8 each; _sceKernelCreateSema and _sceKernelWaitSema 6 each; thread create/start/wait/delete and system time 5 each. These reflect test workload only, not game-wide priorities. Missing-opcode/USSE frequencies are measured only from test logs, never inferred. 0xDEADBEEF is an intentional synthetic missing import.

See [research](RESEARCH.md), [references](REFERENCES.md), [blockers](BLOCKERS.md), [performance](PERF.md) and [private setup](PRIVATE_BUILD.md).
