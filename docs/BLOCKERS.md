# Engine blockers and actual attempts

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
- FSR reference in that same artifact: EASU/RCAS compute output and SceDisplay presentation, maximum absolute channel difference 0/255 with limit 2. General GXM offscreen integration and broader image oracle remain open.
- Driver invalid-file fallback passed [standard emulator 47816956077](https://github.com/diogoteste45/PitayaNative/actions/runs/47816956077). Real custom driver compatibility, Android vendor dependencies/namespace behavior and native-fault isolation remain unverified.
- Compact SCE formats 3–9 have original positive/negative fixtures and pass native/SDK host; lifecycle/TLS and remaining ARM relocation operations not generalized.
- New C stress initially failed STR writeback [47817546035](https://github.com/diogoteste45/PitayaNative/actions/runs/47817546035); bd66eab implements bounded A32 immediate pre/post transfers. [47818607316](https://github.com/diogoteste45/PitayaNative/actions/runs/47818607316) host passes all 14 SDK and one import fixture.
- No commercial input, dumps, frame generation or physical Adreno measurements. Do not label newer APK as fully verified until all exact-SHA required jobs are green.

- Diagnostic JNI test failed in [dc81b34 emulator](https://github.com/diogoteste45/PitayaNative/actions/runs/47817957739/job/146626131397) because Kotlin internal nativeDiagnostics was name-mangled. ea0ecf7 exposes the intended JNI name; both standard and SDK Android instrumentation passed the native snapshot and ZIP tests. Latest fully green APK as of this evidence: [ea0ecf7](https://github.com/diogoteste45/PitayaNative/actions/runs/47818607316/artifacts/16058183481). Later GXM/offscreen and non-driver ELF tests are separate CI candidates.
