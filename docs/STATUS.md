# Pitaya Native engine — v0.1.5-dev

The launcher design and animations are preserved. Only SDK diagnostic integration/version changes were made.

| Area | Status | Evidence / scope |
|---|---|---|
| Engine JNI / native packaging | Working | v0.1.4 full CI run 47786205663, subsequent import fixture builds. |
| Loader | Partial | SCE ELF and plaintext SELF, standard REL and SCE formats 0–2 subset, empty PT_LOAD handling. Original real VitaSDK SELF recompiled in run 47789419173 (9 NID entries). No encrypted content or retail verification. |
| Import linking | Working for tested subset | Generated call targets from actual loader NID table invoke the AAPCS bridge. Synthetic SCE test calls create/wait semaphore and unknown 0xDEADBEEF; desktop and Android emulator passed run 47788634899. Known names logged; unknown NID logged. Library NID carried but dispatch is currently NID-only. |
| Recompiler | Partial | One bounded address dispatcher seeded by module start, executable exports, BL/BLX and imports. ARM/Thumb mode-aware branch/call targets, BX/BLX register dispatch to discovered targets, LR sentinel, PUSH/POP, MOVW/MOVT, PC-relative LDR, basic arithmetic, MUL, explicit shifts and LDM/STM increment-after. Tests run generated C++ (including sdk assembly). Not full per-function CFG, no general switch discovery. |
| Guest ABI | Partial | Guest image copied to bounded contiguous memory, 32-bit base/offset, stack and AAPCS argument words; exit process bridge produces a distinct status. No full TLS, scheduler, process startup or guest ELF ABI. |
| HLE | Partial | Semaphore create/wait/delete, default mutex/event subset, delay, 64-bit system time, read-only file/dir handle APIs tested, and SceDisplay framebuffer capture. Host memory and logs shared with generated guest. No guest threading or controller binding yet. |
| VitaSDK sample | Desktop and Android x86_64 verified | Run 47789419173 sdk job: real SDK assembly, real stub archives, vita-elf-create, vita-make-fself, loader/AOT/HLE, six logged imports, r0=0, two-color 480x272 guest framebuffer asserted. Run 47789611156 completed all SDK, ARM64 packaging and x86_64 emulator jobs, with nine instrumentation tests including the guest frame presentation. |
| Vulkan | Partial | v0.1.4 texture diagnostic; new guest framebuffer upload, fullscreen sampling pipeline and presentation success logging. SDK frame presentation asserted on Android x86_64 in run 47789611156. Physical ARM64 execution remains unverified. This is SceDisplay, **not GXM**. |
| GXM/USSE | Not implemented | GXP header/instruction/parameter parser exists; no functional sceGxm rendering ABI, shader translation, context/draw/display queue. Named calls deliberately remain unsupported. |
| Play | Partial | SDK-specific build includes a Developer-menu `Jogar homebrew de teste` action for bundled homebrew; ordinary game preparation still emits C++ only. No arbitrary game loading or continuous loop. |
| Private workflow | Template only | Private repo not accessible and connector has no create-repo action. Templates in tools/private-build, [instructions](PRIVATE_BUILD.md). Never executed with private data. |
| FSR/FG/custom Turnip | Not changed | Explicitly deferred this round. |

## Verified logs

- [Public main build](https://github.com/diogoteste45/PitayaNative/actions/runs/47788634899): desktop, ARM64 APK and Android x86_64 instrumentation green for SCE import bridge and IO.
- [SDK CPU/framebuffer test](https://github.com/diogoteste45/PitayaNative/actions/runs/47789419173): sdk job green, `SDK homebrew status=0 r0=0`, `SDK guest framebuffer verified: 480x272, two colors`. This proves guest memory contents, not physical GPU rendering.

- [SDK end-to-end Android CI](https://github.com/diogoteste45/PitayaNative/actions/runs/47789611156): all three jobs green; nine instrumentation tests completed, including SdkFrameTest checking the guest import and Vulkan presentation success. [ARM64 APK artifact](https://github.com/diogoteste45/PitayaNative/actions/runs/47789611156/artifacts/16044829164).
- [Native engine CTest and standard APK](https://github.com/diogoteste45/PitayaNative/actions/runs/47789611121): 12/12 desktop CTests passed; Android build and emulator green. SDK-specific test skipped only in the standard build by design.

## Missing NIDs / APIs (not exhaustive)

The first actual SDK sample's six required imports were resolved. The synthetic unknown NID 0xDEADBEEF is intentionally unresolved; named stub errors are exported in the engine log. Remaining planned imports include:

| Function | NID |
|---|---|
| sceKernelCreateThread / sceKernelCreateThreadForUser | 0xC5C11EE7 / 0xC0FAF6A3 |
| sceKernelStartThread / _sceKernelStartThread | 0xF08DE149 / 0xC30B1745 |
| sceKernelWaitThreadEnd / _sceKernelWaitThreadEnd | 0xDDB395A9 / 0xEA5C52F5 |
| sceKernelGetThreadId | 0x0FB972F9 |
| sceKernelAllocMemBlock / sceKernelFreeMemBlock | 0xB9D5EBDE / 0xA91E15EE |
| _sceKernelWaitEventFlag | 0xFCE2F728 |
| sceCtrlPeekBufferPositive | 0xA9C3CED6 |
| sceTouchPeek | 0xFF082DF0 |
| sceGxmInitialize | 0xB0F1E4EC |
| sceGxmCreateContext | 0xE84CE5B4 |
| sceGxmBeginScene / _sceGxmBeginScene | 0x8734FF4E / 0xDBA33160 |
| sceGxmEndScene | 0xFE300E2F |
| sceGxmDraw | 0xBC059AFC |
| sceGxmDisplayQueueAddEntry | 0xEC5C26B5 |

## Unsupported instructions / semantics

IT blocks, VFP/NEON, arbitrary shifted operands, ADC/SBC and most logical operations, LDM/STM other addressing modes and PC/base-list variants, load/store byte/halfword and indexed/writeback variants, atomics/exclusive ops, system/TLS registers, jump table discovery, arbitrary indirect destinations, comprehensive exception handling. Unsupported reachable instructions fail during generation, typically with PC and mnemonic; runtime unknown PC returns -3 and is logged by the engine. The tested ARM fixture does not establish full Thumb2 correctness.

The emulator is x86_64; packaging ARM64 does not prove execution on physical Adreno 610. No commercial game is playable.
