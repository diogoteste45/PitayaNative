# Engine blockers and actual attempts
 
## PR #11
- First Fios initializer reaches missing sceKernelCreateLwMutex. Implemented HLE-only mutex semantics; priority ordering and direct work-area atomic accesses still need dedicated support. Condition-variable HLE releases and reacquires the associated mutex; exact scheduling/callbacks remain incomplete. Retest on physical device; no initializer completion yet.

## PR #10 — physical first-start blocker
- Group linking is now confirmed on device. First libc initializer traps on SUBSNE; exact operands/entry ISA were not captured. New A32 SUB path and entry ISA reconciliation tested with original fixtures only. Privileged exception return remains unsupported in user mode. Retest physical game before claiming initialization or coverage progress.

## PR #9 — remaining blockers
- The sole observed data import rejection is addressed by a real guest flag pointer. Actual group linking may reveal dependency cycles or further strict runtime validation failures; not yet tested on the physical game.
- Five reported module starts need execution; initialization may reach missing imports or unsupported instructions. Existing local interpreter resolves indirect targets at runtime, but lacks full ISA. Independent init arrays and hard timeout for blocking HLE are not implemented. Do not bypass failed starts.
- Main coverage remains 1.25% measured at 7189368, GXP 3/74. No new physical runtime bytes or menu evidence. Full CI must pass before merge.

## PR #8 — remaining blockers
- Original physical duplicate file identity and source not yet measured. Same-name distinct binaries are not discarded. Actual dynamic load order not implemented.
- __sce_libcparam requires real validated process parameter data; missing/unsupported layouts still reject. Unknown imports, dependency cycles, ISA and GXP remain.
- Prior Android checkpoint regression still requires final green CI. Partial bindings are not execution. Main coverage remains last measured 1.25%; no new game FPS or menu evidence.

## PR #7 — export/provider audit
- Actual invalid exported address not available in old device report. Do not claim root cause fixed for PCSE00640; new report distinguishes non-executable/zero/outside/misaligned/truncated, logs only numeric fields. Invalid entries are unavailable, never blindly executed.
- MAINEXPORT attribute classification is corrected. The actual failing module and table attributes were not provided in the earlier ZIP; confirm on device.
- Four ambiguous libc/C++ variable providers and unresolved function exports require exact provider evidence. Partial bindings are not usable if strict group link fails.
- Real primary-image coverage remains 1.25%; unsupported LDREX and indirect target remain, shaders remain 3/74 translated. No menu or physical game initialization confirmed.
- Previous checkpoint test failure fixed in code; wait for final exact SHA CI. Do not merge pending/failed jobs.

## PR #6 — data reference linking
- Checked PRX2 data relocations and local randomized guard implemented; actual libc/C++ provider ABI remains unverified. Unknown data imports still reject, with exact public NID. No guessed object sizes or dummy pointers.
- Remaining work: execute initializers/entry on device, prove C++ objects and runtime, kernel synchronization, libc/libm, audio, offline lifecycle, general shaders, and real coverage. No native crash guarantee; controlled guest faults only. The device's offscreen triangle passed; it is not a game frame.

## PR #5 — remaining blockers

- Corrected PRX2 TLS count/hash field parsing must be retested on the physical device. Unknown actual TLS export encodings remain unbound; cross-module TLS imports and data/variable relocations remain rejected. Exact-version export resolution is conservative, not a complete Vita library loader.
- Main-image CFG metrics now remain comparable across link outcomes. Synthetic pointer-table gains do not establish a real-game improvement. More ARM/Thumb instructions, dynamic control-flow handling and HLE remain needed.
- Contextual USSE diagnostics are not new general shader translations. No shader-specific guessing or commercial shader bytes in CI.
- The offscreen Vulkan triangle verifies a separate host probe, not a guest frame. Physical Adreno 610 correctness/performance and complete guest presentation remain unverified.
- Local header sampling is inconclusive for unknown assets; neither metadata absence nor a readable asset proves every file plaintext. Only already-readable assets are accepted.
- CI must pass all required jobs for the final revision. The actual game boot remains unverified.

## Local TLS / device follow-up (2026-12-08)

- Physical log at 9698827 stops at TLS exports. New parser accepts validated in-template offsets/addresses; arbitrary TLS export descriptor layouts, cross-module TLS imports, variable import relocation semantics, unsupported relocation encodings and cyclic initializers remain explicit blockers. The actual PCSE00640 executable was not supplied with this diagnostic, so its next loader failure is unknown. Retest on the device with the new APK only after CI.
- Static analysis is best effort: if the underlying ELF/SELF cannot be safely mapped, CFG/NID/GXP results are unavailable, not zero. Strict link rejections are recorded even if inspection succeeds.
- Surface-free Vulkan probe measures discovery only. Draws/uploads/barriers/frame times are unavailable until an actual renderer diagnostic; no invented Adreno 610 results.
- Local ARM/Thumb interpreter still bounded; incomplete ISA, HLE, USSE/GXP and continuous Vulkan presentation. No commercial-game playability claim.

## Folder import and module inventory

- User folder imports now reference the SAF tree, preserving original data. Metadata is local only; app analysis copies only bounded executable and optional module files to temporary cache. A revoked grant must be restored by reselecting the folder. Existing VPK copies are not migrated automatically.
- Native local filesystem alias/case tests passed. Android iterator compile failure and shell TSV failure were corrected as recorded in STATUS. Latest Android SAF test and full-folder linked pipeline require their exact CI result; do not claim general guest execution.
- SAF descriptor backend implements regular file open/read/seek/close and bounded metadata-based file/directory stat and enumeration. Provider may return nonseekable streams; metadata can be unknown; no universal provider compatibility claim. Native worker-thread Java callback lifetime and general imported-game runtime are not implemented. The test uses a synchronous JNI callback on its owning thread.
- Only exact imported library/NID matches with executable exports are candidates, not validated runtime modules. Encrypted SELF or unsupported compression/relocation is reported; no decryptor. Additional module initializers/TLS can reject the loader.
- Presence of sce_pfs is not proof of encrypted data. Require already-readable plaintext assets, do not bypass PFS or request keys. CI never consumes retail data/, sce_sys/, sce_pfs/ or archives; no game files in Git/public artifacts.

## Same-repository guest pipeline: new evidence

- The earlier separate private template is superseded. Production runs intentionally fail while the repository is public. Owner must make it private before adding any release asset. No real release was accessed and no commercial content entered Git, logs or artifacts.
- Earlier SDK-manager failure [47845139799](https://github.com/diogoteste45/PitayaNative/actions/runs/47845139799) was corrected by 8d228a2; the baseline synthetic build [47845712873](https://github.com/diogoteste45/PitayaNative/actions/runs/47845712873) passed.
- [47849206952](https://github.com/diogoteste45/PitayaNative/actions/runs/47849206952) failed the stricter source guard because a preexisting research-only gitlink was omitted. 9bd8d72 explicitly permits it; [47849700678](https://github.com/diogoteste45/PitayaNative/actions/runs/47849700678) passed both real privacy gate rejection paths and staged-binary rejection even when disguised as text in the working tree.
- [47850793803](https://github.com/diogoteste45/PitayaNative/actions/runs/47850793803) verifies synthetic ingestion including API digest mismatch, report-only and ARM64 build. The guard is not a whole-history or encoded-payload copyright scanner, nor can Actions atomically prevent an owner changing visibility.
- Loader supports checked plaintext SELF/ELF subsets and initialized per-thread single-module TLS; dynamic/multi-module TLS, remaining relocations, variable imports and module initialization are not complete. Report may stop at an unsupported loader category. No commercial compatibility measurement.
- Bounded guest watchdog handles guest instruction loops and controlled failures; it is not native crash isolation or a guarantee against all Android/driver/HLE hangs. Fault snapshot is process-local, not a post-SIGSEGV minidump. General guest execution still unavailable.
- SceAppUtil, full libc/libm, full GXM and scheduler remain incomplete. SDK test frequencies cannot rank missing commercial NIDs. No frame generation or device benchmark added.

## Recorded CI attempts (not artificial retries)

- **Quad/GXP**: [47801869830](https://github.com/diogoteste45/PitayaNative/actions/runs/47801869830) / [47801984176](https://github.com/diogoteste45/PitayaNative/actions/runs/47801984176): pinned external compiler missing array include. Fixed in a8b03fc4. [47802075072](https://github.com/diogoteste45/PitayaNative/actions/runs/47802075072): Cg frontend disabled; enabled glslang in f2b42c95. [47802471387](https://github.com/diogoteste45/PitayaNative/actions/runs/47802471387): frontend rejects position expression. Switched to upstream IR backend in b740f1ad (original generated GXP, not source Cg CLI). [47802847990](https://github.com/diogoteste45/PitayaNative/actions/runs/47802847990): SELF/AOT succeeded but quad CTest failed. [47803067778](https://github.com/diogoteste45/PitayaNative/actions/runs/47803067778): preserved failing trace, GXP interface table out of range. Versioned 0x98/0x9c bounds fix 900ae6b3. Retest 47803379099 passed all five SDK host tests, including quad capture. Android GPU readback subsequently passed in 47803872752.
- **CPU**: VEXT alias failures in SDK CI; Capstone decoded VEXT.64 and immediate scaling needed. Fixed in b60c67f7, successful SDK [47800975462](https://github.com/diogoteste45/PitayaNative/actions/runs/47800975462).

## Other outstanding work (no fabricated three-attempt claims)

- A1–A3: cube/PVRTC/mip chain, unrestricted shaders, depth/stencil, multiple draws, uniforms and render targets, full GPU lifetimes and callbacks remain. Quad path is narrow and not a general GXM implementation.
- A4: no async texture upload, persistent translated SPIR-V cache or benchmarking. Need actual continuous renderer and real device traces.
- B5: AAudio playback compiled, PCM verified in host sink. Missing ring/resample, guest-clock timing and Android playback test.
- B6: input ABI snapshots only; Android-to-guest event routing and profile application remain.
- C7: coverage not 95%; incomplete CPU instructions, indirect dispatch, ELF/SELF relocations and module ABI. Need more independent original SDK programs and differential oracle, not guesses.
- C8–C9: kernel event wait subset and guest libc heap/string subset have tests; scheduler, timer, condvar, msgpipe, lwmutex, module loading, full libc/libm, savedata lifecycle and networking remain.
- D10–D12: no general native game loader/run loop, crash screen or complete FSR1 EASU/RCAS compute graph. Frame generation deferred until continuous frames/motion exist. Custom Turnip needs safe loader/device validation. Diagnostic ZIP is implemented and tested for the contained log/report files.
- E13: private templates have not been executed by the owner; no private repo access. No commercial payload in public repository. Guard checks tracked files, not all historical commits.
- F14: latest fully green APK and current experimental runs must be distinguished. Linux ARM64 is not Android ARM64 execution; emulator x86_64 is not Adreno 610.

The requested 90-minute continuous session and three independent attempts for every outstanding feature were not fulfilled; do not mark unattempted work as tested or blocked by three runs. See STATUS for evidence and latest verified build.

## December 7 continuation from 5616246d

- **SDK ABI/files:** [47806647741](https://github.com/diogoteste45/PitayaNative/actions/runs/47806647741) and [47807140111](https://github.com/diogoteste45/PitayaNative/actions/runs/47807140111) failed sceIoOpen with "absolute path". The savedata mount stripped ten characters instead of eleven. Fix 4f58c9d3: SDK host seven tests and import test passed in 47807589293. Native IO test initially failed because the fixture did not create the savedata directory (47807589264); corrected fixture setup in 08380dc6 and native 20/20 then passed in 47807832458. These were actual failures and corrections, not fabricated retries.
- **Cube:** 47807140111 captured correct static geometry/depth but overall SDK failed due to the independent file fixture. SDK native tests green after savedata correction. GPU presentation validation is a separate Android job; not verified at this snapshot.
- **Loader documentation:** direct public wiki requests for SELF, SceGxm and SceKernelThreadMgr failed with anti-bot access denial; the SDK specification PDF was not retrieved in full. These are source-access attempts, not three independent relocation implementation attempts. Implemented only verified alignment/TLS metadata, not guessed encodings.
- **Remaining graphics:** no generalized stencil/blend/cull/viewport/multi-stream/uniform pipeline, PVRTC decoder, full queue/lifetime model or continuous renderer. Shader cache is now implemented and tested; asynchronous upload/barrier optimization remains.
- **FSR/Turnip/FG:** no connected offscreen compute graph, device driver validation or real frame history. Not attempted as fake functionality; no three genuine implementation attempts available.
- **Commercial compatibility:** no input or private CI provisioned, so no retail opcode frequency or game execution benchmark. Original tests do not validate an arbitrary game.

The earlier ledger is historical; [STATUS](STATUS.md) supersedes outdated pending/coverage claims. The requested 90-minute uninterrupted session and three real attempts for every outstanding item were not achieved. Do not label partial or unattempted features complete.

## December 7 continuation from 67cd111a

The rotating cube closes the earlier static-cube Android uncertainty. See STATUS for superseding evidence.

- Matrix shader: [47810506002](https://github.com/diogoteste45/PitayaNative/actions/runs/47810506002) failed original compiler resource validation; float3 position fixed at 56ba5bae, then [47810770696](https://github.com/diogoteste45/PitayaNative/actions/runs/47810770696) green. Original matrix profile and Android GPU readback passed in 3828da89, [47811658873](https://github.com/diogoteste45/PitayaNative/actions/runs/47811658873).
- Input: [47812109285](https://github.com/diogoteste45/PitayaNative/actions/runs/47812109285) failed TST immediate. Implemented A32 modified-immediate carry; [47812540658](https://github.com/diogoteste45/PitayaNative/actions/runs/47812540658) passed input tests and Android instrumentation with staging ring. [47812540662](https://github.com/diogoteste45/PitayaNative/actions/runs/47812540662) still failed the native ISA flag assertion; [47813405170](https://github.com/diogoteste45/PitayaNative/actions/runs/47813405170) exposed correct arithmetic but NZCV zero, identifying ADC/SBC non-S flag writes. Encoded S-bit correction at 8c1910e3 passed [47813706830](https://github.com/diogoteste45/PitayaNative/actions/runs/47813706830) 22/22.
- Multimodule: [47812847370](https://github.com/diogoteste45/PitayaNative/actions/runs/47812847370) failed unsupported ldm sp!, {pc}. Added bounded LDM PC branch/writeback at 39c18e40; module-test passed in [47813405170](https://github.com/diogoteste45/PitayaNative/actions/runs/47813405170) even though the separate ISA flag test failed; both passed at 8c1910e3. Only original plaintext fixtures. Compact SCE relocation record encodings 3–9 and module/TLS initialization remain unsupported; no guessed format handling.
- PVRTC1: native pixel test green in [47810954348](https://github.com/diogoteste45/PitayaNative/actions/runs/47810954348); remaining format/oracle coverage and device testing are incomplete. Async upload ring verified with input readback, but frame-overlap performance not measured.
- FSR: compute preparation, no real EASU/RCAS, no profile application, no dispatch/image comparison. Turnip: no safe custom ICD loader or real-device fallback validation implemented. Both documented, not claimed complete. No frame generation or commercial-game work undertaken.
- Final APK: separate latest code runs may still be active; only designate completed green revisions as fully verified. No promise of a thirty-minute uninterrupted session; no fabricated device data.

## Continuation from 3866e65f

- SDK emulator [47815129716](https://github.com/diogoteste45/PitayaNative/actions/runs/47815129716) failed sine drain. Removing -noaudio and provisioning PulseAudio in 2fb16d0 did not by itself fix it ([47816639512](https://github.com/diogoteste45/PitayaNative/actions/runs/47816639512)); retained artifact shows AAudio state 3 (STARTING), read 0, written 64. ea0ecf7 uses a shared normal-performance stream, pads short writes with silence to the hardware buffer threshold while requiring consumption of the actual guest PCM, and makes the PulseAudio socket explicit. Validated in [SDK emulator](https://github.com/diogoteste45/PitayaNative/actions/runs/47818607316/job/146629116714), guestSineAudioDrain passed and log reports actual PCM write/drain.
- FSR reference in that same artifact: EASU/RCAS compute output and SceDisplay presentation, maximum absolute channel difference 0/255 with limit 2. Original GXM textured-quad offscreen EASU/RCAS and final presentation subsequently passed e921e8c [SDK emulator](https://github.com/diogoteste45/PitayaNative/actions/runs/47819775948/job/146633147547). General multi-draw/continuous rendering and broader image oracle remain open.
- Driver invalid-file fallback passed [standard emulator 47816956077](https://github.com/diogoteste45/PitayaNative/actions/runs/47816956077). Real custom driver compatibility, Android vendor dependencies/namespace behavior and native-fault isolation remain unverified.
- Compact SCE formats 3–9 have original positive/negative fixtures and pass native/SDK host; lifecycle/TLS and remaining ARM relocation operations not generalized.
- New C stress initially failed STR writeback [47817546035](https://github.com/diogoteste45/PitayaNative/actions/runs/47817546035); bd66eab implements bounded A32 immediate pre/post transfers. [47818607316](https://github.com/diogoteste45/PitayaNative/actions/runs/47818607316) host passes all 14 SDK and one import fixture.
- No commercial input, dumps, frame generation or physical Adreno measurements. Do not label newer APK as fully verified until all exact-SHA required jobs are green.

- Diagnostic JNI test failed in [dc81b34 emulator](https://github.com/diogoteste45/PitayaNative/actions/runs/47817957739/job/146626131397) because Kotlin internal nativeDiagnostics was name-mangled. ea0ecf7 exposes the intended JNI name; both standard and SDK Android instrumentation passed the native snapshot and ZIP tests. Latest fully green APK as of this evidence: [ea0ecf7](https://github.com/diogoteste45/PitayaNative/actions/runs/47818607316/artifacts/16058183481). Later GXM/offscreen and non-driver ELF tests are separate CI candidates.

- Unknown executable magic is diagnosed separately from malformed known ELF/SELF; encryption remains undetermined. No CFG/NID report can be generated from an unknown-format executable. No retail bytes used in CI.

- Module inspection now inventories ordinary function/variable entries even for SCE libraries with initializers or TLS tables. These libraries are marked inspection-only and explicitly rejected by the executable linker. TLS imports/exports and module initialization runtime are still blockers; this change helps identify which missing imports can be supplied by the game's own modules.

- Conservative T32 TBB/TBH decoding for adjacent narrow CMP/BHI/PC-relative tables (bounded table entries and executable targets) and shifted ADD/ORR operand lifting. Unknown table forms remain explicit failures; no claim of arbitrary indirect branch coverage. Original switch fixture exercises both table widths and out-of-range default cases; CI validation pending at commit creation.

- Prototype multi-module startup now orders ordinary function-provider dependencies, emits initializer entry addresses, runs zero-argument initializers before main in the linked runtime, and packs module-local TLS templates into a per-thread allocation with MRC resolved by executable module range. Cross-module TLS symbols, variable imports, ambiguous exports, cycle handling beyond rejection, module stop/unload, and actual Android retail launch remain unsupported. Original native fixture tests initializer -> TLS -> imported function; CI pending.

## Current blockers: PR29 baseline (397c1725)
Actual local default eboot.bin, CI artifact 16264914976: 60/74 full translations. Shader ordinals and structural diagnosis (no proprietary instruction words):

| Ordinals (1-based) | Size in bytes (in order) | First verified blocker |
|---|---|---|
| 17, 25, 30, 31 | 571, 528, 594, 567 | Primary instruction 2, VNMAD (class 1), reads SA14/SA10/SA18/SA14 respectively, outside default 8/4/12/8-word window. Secondary program writes those registers. Compact live SA push ABI implemented; retest required. |
| 3, 12, 20, 23 | 643, 596, 647, 662 | Flags 0x180803 not accepted by bounded straight-line profile; branch/gradient control-flow semantics remain unsupported. Existing descriptor bytes and query match two-texture layout. |
| 13, 22, 29, 32 | 714, 691, 648, 687 | Flags 0x18080b not accepted; branch/gradient/alpha phase variant. Need CFG and register merge semantics. |
| 36 | 368 | Fragment interface rejection; one sampler, 4 uniform words, 10 primary instructions including VCOMP. No equivalent general one-sampler VCOMP lowering yet. |
| 74 | 319 | Vertex interface rejection; 4 default uniform words, 5 primary instructions, different PA mask and output layout. No verified stream ABI for this profile. |

Default executable reaches entry after 7 starts, stops at sceKernelLoadStartModule (NID 0x2dcc4afa, library 0xcae9ace6, thread 1, PC 0x81305f20, R0 0x8136aa28, R1-R8 zero, R9 0x811ec055, R10-R11 zero, R12 0x81305f20, SP 0x91822fc0, LR 0x8136a9fb, flags 0x60000000). The pointed string requests the third-party Mai loader. LINK_POLICY forbids automatic alternate selection or third-party loader emulation. This is an explicit blocker, not an HLE success stub. Runtime reach 74/3,582,528 bytes, no frames. No Adreno test. New shader regressions are original CPU/structural fixtures; per-correction SDK pixel validation not yet implemented.

## PR30 corpus retest (adba256)
Four external-SA failures (17,25,30,31) now translate; 64/74 total. Remaining 10: eight branch/gradient (3,12,13,20,22,23,29,32), one VCOMP fragment (36), and one offset vertex (74). New offset vertex candidate requires exact CI retest. The branching programs have two gradient samples, temporary banks and predicate-dependent paths; do not simply execute both branches or ignore branch instructions. The default eboot still requests the unsupported third-party loader; zero gameplay frames. SDK-generated pixel fixtures for these exact operations are not available; the new original GXP Vulkan readback tests target their semantics.

PR #31 corpus rerun: vertex ordinal 74 now translates; ordinal 36 remains the single-sampler scalar color program before the next PR. Ordinals 3,12,13,20,22,23,29,32 require branch/predicate merges and explicit gradients with valid derivative semantics. SDK homebrew CI is separate from original synthetic Vulkan pixel fixtures; no device gameplay claim.

## Dynamic module request (PR32 corpus)
The eight remaining shaders are fragment ordinals 3,12,13,20,22,23,29,32. Their first rejection is profile/phase validation; conditional control flow, register merges and gradients are still not implemented. Ordinal 36 now translates in CI host artifact 16269716943. Default entry still requests mai.suprx, app0:/mai_moe/mai.suprx, present, 87,866 bytes, SELF v3 ARM with all three relevant segment flags marked plaintext/uncompressed. No runtime behavior inferred from those flags. General incremental linker, dynamic TLS, safe module start/stop/unload and lookup APIs are not implemented. Third-party loader execution or protection bypass is not implemented. Do not claim runtime advancement: 74 bytes, zero frames. Read-only six-argument diagnostic added, not an HLE implementation.

PR33 retest confirms unchanged runtime and 66/74; actual option pointer 0x91822fcc, status pointer zero, flags and argument count zero. The requested external loader remains unexecuted; a complete general dynamic loader needs incremental relocation/linking, executable mapping, thread-safe TLS growth and lifecycle tracking. The new forward shader branch subset attempts the remaining eight fragment programs, but unsupported opcodes/fields and derivative assumptions must be checked with exact CI artifact. Original Vulkan pixel tests are not physical Vita/Adreno validation.

## PR34 follow-up: runtime loading
74/74 embedded shaders translated in the exact previous host retest; physical rendering and runtime remain unverified. The first runtime blocker is still NID 0x2dcc4afa. Module metadata is recognized; the current link-plan code does not execute or register the requested loader. Remaining engineering: stable guest module arena, worker synchronization, TLS growth per thread, lifecycle/UID tracking, safe unload with reference checks, and guest ABI/error validation. Private release execution cannot run in a public Actions workflow under the existing guard. No new runtime bytes or game frames measured.

## PR36 retest and guest API boundary
PR35/36 merged after ten required jobs each. PR36 host artifact 16273661376 still translates 74/74 and executes 74 main bytes (7/7 starts, zero frames). Module request mai.suprx, app0:/mai_moe/mai.suprx, present 87866 bytes, SELFv3 ARM, three marked-plaintext uncompressed segments, flags/args zero, option size 4. Current ordinary module ABI candidate is restricted to sce_module libraries; no third-party loader behavior implemented or attempted. This is a runtime support/policy boundary, not evidence that the file is encrypted. Remaining: dynamic TLS, separate lifecycle states, query registry covering preloaded modules, worker synchronization, external-loader-independent supported execution, and exact Vita error semantics for unsupported cases. CI public release-input job remains disabled by privacy gate.

## PR37 retest
Ordinary guest load-start and stop-unload passed synthetic CI; real game unchanged (74 bytes, zero frames). mai.suprx is present with recognized plaintext-marked SELF metadata, but is outside ordinary sce_module scope. No automatic alternate selection or external loader behavior. Separate lifecycle/query candidate is under validation. TLS-bearing dynamic modules and concurrent worker-safe lifecycle remain unsupported. Public repository guard unchanged.
