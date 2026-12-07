# Engine blockers and actual attempts

## Recorded CI attempts (not artificial retries)

- **Quad/GXP**: [47801869830](https://github.com/diogoteste45/PitayaNative/actions/runs/47801869830) / [47801984176](https://github.com/diogoteste45/PitayaNative/actions/runs/47801984176): pinned external compiler missing array include. Fixed in a8b03fc4. [47802075072](https://github.com/diogoteste45/PitayaNative/actions/runs/47802075072): Cg frontend disabled; enabled glslang in f2b42c95. [47802471387](https://github.com/diogoteste45/PitayaNative/actions/runs/47802471387): frontend rejects position expression. Switched to upstream IR backend in b740f1ad (original generated GXP, not source Cg CLI). [47802847990](https://github.com/diogoteste45/PitayaNative/actions/runs/47802847990): SELF/AOT succeeded but quad CTest failed. [47803067778](https://github.com/diogoteste45/PitayaNative/actions/runs/47803067778): preserved failing trace, GXP interface table out of range. Versioned 0x98/0x9c bounds fix 900ae6b3. Retest 47803379099 passed all five SDK host tests, including quad capture. Android GPU readback pending at snapshot.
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
