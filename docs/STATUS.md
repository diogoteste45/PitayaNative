# Motor Pitaya — v0.1.4-dev

Status reflects implemented code and the tests it contains; a feature is verified only on a successful Actions run. See [current CI](https://github.com/diogoteste45/PitayaNative/actions/workflows/build.yml).

| Step | Status | Scope / evidence |
|---|---|---|
| 1 Engine JNI | Working integration | Separate engine shared library; APK packaging check; JNI startup records `engine loaded` to the exportable log. Full CI passed on commit 59e0663. |
| 2 Loader | Partial | Standard ELF, BSS, standard REL subset; Vita SCE ELF and plaintext SELF v3, zlib, SCE reloc formats 0–2 subset, import/export NID tables. Synthetic fixtures, no commercial-game validation. |
| 3 Recompiler | Partial | Capstone ARM/Thumb decoder; bounded direct CFG for one entry function, NZCV, conditional ops, basic integer arithmetic, LDR/STR, branches/return. Generated C++ compiled and executed by desktop CTest; CI passed for commit 4b9583e. No complete ISA, IT, VFP/NEON, calls or guest OS integration. |
| 4 HLE | Partial | Prototype NID dispatch, semaphores, events, nonblocking mutex subset, memory allocator, read-only mounts, controller/display state. Named stub logger; actual guest dispatch/import linking absent. |
| 5 Graphics | Partial | System-Vulkan Android swapchain; original triangle reported working by user. Added sampled texture, barriers, persistent pipeline cache and bounded GXP metadata parser. Native APK build succeeded for 5060c2f. New texture execution needs test results. GXP to SPIR-V translator and real GXM ABI absent. |
| 6 Game build | Partial | CI cross-builds trusted synthetic guest ELF→C++→ARM64 shared lib, packages it, Android invokes via dlopen/dlsym. User game button still generates C++ only, no Play button or full game loop. No dumps uploaded. |
| 7 FSR/FG | Not implemented | No real guest frame stream to integrate compute passes or motion interpolation. UI preference storage is not an optimization. |
| 8 Documentation | Updated | README, STATUS, BLOCKERS and module notes describe the limits. |

The Android emulator tests run x86_64, not a physical Adreno 610. The ARM64 APK packaging check does not establish ARM64 execution. Do not infer commercial-title compatibility from synthetic tests.

References for SCE format and NIDs: [VitaSDK toolchain](https://github.com/vitasdk/vita-toolchain), [Vita headers 3.60 database](https://github.com/vitasdk/vita-headers/tree/master/db/360), [Vita3K](https://github.com/Vita3K/Vita3K) for format research only. No Vita3K engine linked.
