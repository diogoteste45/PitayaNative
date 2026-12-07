# Pitaya Native engine — v0.1.6-dev

Scope: original fixtures only; no commercial game has been executed. All evidence comes from GitHub Actions. The launcher is preserved except the SDK diagnostic launch mode and version.

## Verified runs

- [Build / CTest + SPIR-V validation](https://github.com/diogoteste45/PitayaNative/actions/runs/47794283263): green before GXM ABI integration.
- [SDK GXM presentation milestone](https://github.com/diogoteste45/PitayaNative/actions/runs/47795300460): SDK, ARM64 APK packaging and x86_64 Android instrumentation green. The actual guest GXM draw is rendered with guest vertex/index buffers and translated SPIR-V, not the hardcoded diagnostic triangle.
- [ARM64 Linux native tests](https://github.com/diogoteste45/PitayaNative/actions/runs/47795461406): 16/16 CTests; runner reports no KVM and no installed Android emulator. This is not Android/Adreno validation.
- [SDK separated modes and coverage](https://github.com/diogoteste45/PitayaNative/actions/runs/47796587628): SDK CTest job green: combined, display-only, GXM-only and import-test; GXM-only rejects any SceDisplay framebuffer call. Android jobs must be checked independently. [Coverage](https://github.com/diogoteste45/PitayaNative/actions/runs/47796587628/artifacts/16049755353) and [missing NID/opcode frequency](https://github.com/diogoteste45/PitayaNative/actions/runs/47796587628/artifacts/16050200299).

- [Full strict GXM-only Android run](https://github.com/diogoteste45/PitayaNative/actions/runs/47795908566): all jobs successful; 10 Android instrumentation tests finished, including the GXM-only draw and absence of SceDisplay. [Verified ARM64 SDK test APK](https://github.com/diogoteste45/PitayaNative/actions/runs/47795908566/artifacts/16049511694). [Standard build on the same commit](https://github.com/diogoteste45/PitayaNative/actions/runs/47795908605) also green. The later CTest/report workflow and documentation changes do not alter the Android guest renderer.

## A–F implementation ledger

| Item | Status | Implemented/tested and limits |
|---|---|---|
| A1 integer CPU | Partial | ARM/Thumb conditional dispatch, Thumb IT fixture, LDM/STM IA/IB/DA/DB (restricted register lists), byte/halfword/signed/pair load/store, UXT/SXT, CLZ/REV/RBIT, bitfield ops, long multiply/MLA, basic divide. SDK integer assertions and CTests pass. Saturation/Q, general shifted operands, writeback variants and complete ISA/flags missing. |
| A2 VFP/NEON | Partial, SDK verified | Aliased S/D/Q bank, scalar add/sub/mul/div/sqrt, comparisons, conversion, VMRS, loads/stores and moves; basic NEON VADD/VSUB/VMUL, VDUP, VLD1/VST1. Tested SDK scalar conversion/mul/add/sqrt/comparison and vector integer duplicate/add/mul/load/store. FPSCR exceptions/rounding, VEXT/VZIP and full NEON shifts/lane forms incomplete. |
| A3 indirect execution | Partial | BL/BLX/BX and runtime dispatch to discovered guest addresses. Unknown PC fails explicitly and is logged. TBB/TBH, arbitrary dynamic code and general switch discovery not implemented. |
| A4 discovery | Partial | Entry, executable exports, direct branch targets, imports and conservative data/PC-relative pointer seeds that resolve to PUSH prologues. Emits actual instruction count and unique executable-byte coverage. Not a whole-program instruction census. |
| A5 tests | Working for subset | One original VitaSDK homebrew with distinct integer, FP/vector, thread and GXM probes; CTest combined/display-only/GXM-only modes and separate synthetic ISA/IT fixtures. Not exhaustive per-opcode differential testing. |
| B6 threads/TLS | Partial, SDK verified | Native std::thread workers, isolated stack, start/wait/exit/delete, thread ID, 64 bounded TLS slots, delay. Worker returns 42 through sceKernelExitThread. Safe join on shutdown. Guest priorities and full TLS/process ABI not implemented. |
| B7 synchronization | Partial | Semaphore, mutex, bounded waits/timeouts, event create/set/clear/delete. Full wait-event semantics, lwmutex/condvar/MsgPipe/timers, scheduler and precise Vita errors missing. |
| B8 memory | Partial | Reusable aligned guest allocation/free; AllocMemBlock/GetMemBlockBase/FreeMemBlock; tested logical user/CDRAM/PHYCONT layouts. No actual GPU/physical contiguous placement, VM permission model or full Vita heap. |
| B9 I/O | Partial | POSIX descriptors, open/read/write/close/seek32/64, directory enumeration, stat, mkdir/remove; ux0:/app read-only and ux0:/data / savedata0:/ constrained writable mappings. Host sandbox tests green. Real installed-game mount lifecycle, async IO and complete stat/error ABI missing. |
| B10 input | Partial | Controller ABI snapshot, digital/analog fields and sampling mode tested in host fixture. Not connected to live Android/game profiles; touch missing. |
| B11 modules | Partial | Basic memcpy/memmove/memset/strlen/memcmp and RTC tick; audio/net/sysmodule named unsupported stubs. No full libc/libm, AppUtil savedata lifecycle or audio output. |
| C12 GXM ABI | Partial, SDK verified | Initialize, one context/target/patcher, register GXP, create vertex/fragment programs, bind programs/stream, linear color surface, sync handles, BeginScene, indexed Draw, EndScene and one DisplayQueueAddEntry. Explicit errors for unsupported options. No general resource lifecycle or GPU sync/callbacks. |
| C13 USSE | Partial | Decode GXP header/parameters/primary/secondary/literals; narrow identity VMOV vertex float4 and literal-backed F16 RGBA fragment to SPIR-V. Mutation test verifies shader constants matter; spirv-val passes. Unsupported word fails with word index/hex. No general float ALU, texture sampling, varying/uniform lowering. Original bounded shader containers, not retail shader corpus. |
| C14 render state | Partial | One indexed triangle draw uses guest vertex/index data and translated modules in real Vulkan pipeline; color surface and sync handles validated. No guest render-target writeback, blend/depth/stencil state, textures, tiled/swizzled/compressed formats or real display callback. |
| C15 caches | Partial | Existing persistent Vulkan pipeline cache with device UUID check; translated shaders held in memory. No persistent SPIR-V cache. Actual GXM untextured triangle presentation tested, textured/3D target not reached. |
| D16 launch | Partial | Developer-menu bundled SDK test launches fullscreen GXM path; log records status, guest PC, last NID/library; worker teardown. No arbitrary game library loading, ongoing frame loop, live audio/input, guest crash recovery or game pause/resume. |
| D17 ARM64 | Partial | Native Linux ARM64 CTest green, Android ARM64 APK packages engine and guest library. No KVM or Android emulator on tested ARM64 runner. No physical Adreno 610 log. |
| D18 optimization | Not implemented | No final offscreen render graph for compute EASU/RCAS; no continuous frame stream for FG; no custom ICD loading integration. System Vulkan only. |
| E19 private build | Template, guard verified | Private ingestion/reusable AOT workflow with same-private-repo run check, pinned SHA, quiet build, library + checksum artifact, seven-day retention. Public tracked-input guard tested. Private repo not provisioned or run; no playable commercial APK. |
| F20 reporting | Working | This ledger, blocker list, coverage and observed frequency artifact. |
| F21 APK | Working packaging | SDK debug ARM64 APK artifact generated on successful android job; emulator and native host are separate. |

## Observed missing NIDs/instructions (frequency, original fixtures only)

From [SDK CTest logs and report](https://github.com/diogoteste45/PitayaNative/actions/runs/47796587628/artifacts/16050200299):

| Count | NID or instruction | Meaning |
|---:|---|---|
| 1 | 0xDEADBEEF | Intentional synthetic unimplemented import. |
| 0 observed | Unsupported instruction | Successful original SDK fixture, not coverage of all ARM instructions. |

**Coverage of this SDK executable:** 369 decoded guest instructions, 1,476 unique decoded executable bytes / 2,772 executable bytes = **53.25%**. The denominator includes padding, literal data and import stubs; not percentage of the ARM ISA or a game's instructions. 30 NID entries in earlier equivalent GXM fixture. See linked artifact for exact current counts.

## Remaining named NIDs (untested, no measured frequency)

| API | NID |
|---|---|
| _sceKernelWaitEventFlag | 0xFCE2F728 |
| sceKernelChangeThreadPriority | 0xBD0139F2 (explicit unsupported return) |
| sceTouchPeek | 0xFF082DF0 |
| sceAudioOutOpenPort / Output / ReleasePort | 0x5BC341E4 / 0x02DB3F5F / 0x69E2E6B5 |
| sceNetInit / Term / Socket | 0xEB03E265 / 0xEA3CC286 / 0xF084FCE3 |
| sceSysmoduleLoadModule / IsLoaded / UnloadModule | 0x79A0160A / 0x53099B7A / 0x31D87805 |

Further absent API families: lwmutex, condvars, MsgPipe, timers, apputil, most libm/libc, audio, GXM texture/uniform/depth/scene state and full resource lifecycle. No retail import trace exists to rank them by frequency. Unknown NIDs are logged with an explicit error.

Remaining instruction/semantic families: ADC/SBC, most logical and shifted operands, saturating operations/Q, TBB/TBH, indexed/writeback memory variants, LDM/STM PC/base-list variants, atomics/exclusives, complete system/TLS registers, full VFP rounding/exception flags and NEON lane/shuffle/shift variants. Failure includes address/mnemonic/opcode or undiscovered PC. Loader remains plaintext-only with incomplete SCE relocations and module linking.

No commercial game playable; no device-specific FPS claims.
