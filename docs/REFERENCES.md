# Research provenance — 2026-12-07

Reference-only policy: no external implementation, opcode table, shader source or game-specific patch is to be pasted into Pitaya. Public ABI facts (NIDs, sizes, enum values) may be used with attribution. Existing dependencies retain their own licenses; the Pitaya project license remains undecided.

| Reference | License observed | Scope |
|---|---|---|
| [Vita3K](https://github.com/Vita3K/Vita3K) | GPL-2.0 (repository metadata and README; not GPL-3.0) | Emulator architecture and GPU/HLE subsystem inventory |
| [vita-headers](https://github.com/vitasdk/vita-headers) | MIT | ABI declarations and firmware NID database |
| [vita-toolchain](https://github.com/vitasdk/vita-toolchain) | MIT | SCE ELF, module metadata and relocation documentation |
| [VitaSDK samples](https://github.com/vitasdk/samples) | No repository-level SPDX detected; individual sample terms need checking | Test scenarios, not copied examples |
| [HENkaku wiki](https://wiki.henkaku.xyz/vita/) | Not verified | Direct requests to SELF, SceGxm and SceKernelThreadMgr were denied by Anubis; do not claim inspected content |
| [Project Nativ](https://github.com/TheLostPantheon/nativ) | GPL-2.0 | ARMv7 AOT, module/runtime division, per-version manifests |
| [nativ-SP](https://github.com/Luufen/nativ-SP) | GPL-2.0 | Android export, launcher and versioned game packs |
| [vitarecomp](https://github.com/sp00nznet/vitarecomp) | MIT | Plaintext loader, function analysis, reusable ARM runtime |
| [ss-delta](https://github.com/vita-recomps/ss-delta) | MIT except specified Vita3K-derived GPL-2.0-or-later components | AOT modules with emulator-derived runtime, Android packaging |
| [Peanuts Native](https://github.com/igawa6/peanuts-native) | Root MIT; distributed app README declares GPL-3.0-or-later | Switch ARM64 rewrite, device build and cache lifecycle |
| [XenonRecomp](https://github.com/hedge-dev/XenonRecomp) | MIT | Explicit CPU context, indirect lookup, switch-table metadata |
| [N64Recomp](https://github.com/N64Recomp/N64Recomp) | MIT | Symbol-driven functions, overlay dispatch, runtime split |
| [ReXGlue SDK](https://github.com/rexglue/rexglue-sdk/blob/main/LICENSE) | BSD-3-Clause, Xenia attribution | Integrated runtime and code generation |
| [vitaGL](https://github.com/Rinnegatamante/vitaGL) | LGPL-3.0 | GL-to-GXM abstraction (opposite direction to Pitaya) |
| [enbornx_vita](https://github.com/Rinnegatamante/enbornx_vita) | MIT | Android .so loader on Vita, softfp ABI bridge |
| [vita2hos](https://github.com/xerpi/vita2hos) | Not confirmed from repository metadata | Vita-to-Switch API translation; no reuse |
| [open-shacccg](https://github.com/frangarcj/open-shacccg) | MIT | Existing CI-only pinned dependency for original GXP test generation; not linked into APK |

The previous CI already builds open-shacccg externally from a pinned revision, and embeds resulting shaders generated for original test inputs in its test-only guest artifact. This is distinct from importing upstream shader sources. Existing third-party submodules are not claimed to be original Pitaya code. This is a provenance record, not a legal clearance or an independent two-team clean-room audit.

## Change review
Compared public tree changes from 5616246d through 713bd4b1: no new vendor tree, submodule, imported shader source or generated third-party implementation. New implementation and fixtures were written for this project using public ABI facts. Existing third-party dependencies remain separately licensed. This review covers this change set, not a formal independent clean-room audit of all history or patent clearance.

- [Khronos Data Format 1.4, sections 24.2–24.3](https://registry.khronos.org/DataFormat/specs/1.4/dataformat.1.4.inline.html#PVRTC): public format specification, equations and bit fields only; independent decoder, no SDK decompressor source copied. Vita texture format and control words from MIT VitaSDK headers. Specification copyright Khronos; no text or implementation imported.

- Matrix fixture: public [VitaSDK GXM ABI](https://docs.vitasdk.org/group__SceGxmUser.html) (MIT headers/NIDs) and the existing pinned open-shacccg (MIT) compiler interface. CI generated the original transform+UV fixture; observed its instruction stream and parameter metadata in run 47810770696. Narrow full-stream recognition and independent SPIR-V dot products; no general USSE instruction table or shader source imported. The default uniform container 14 uses sceGxmSetVertexDefaultUniformBuffer, not the numbered buffer API. Vulkan push constants lower this one 64-byte guest buffer.

- [AMD GPUOpen FSR 1 overview](https://gpuopen.com/fidelityfx-superresolution/) and [FidelityFX-FSR](https://github.com/GPUOpen-Effects/FidelityFX-FSR) (MIT): reference for the two-pass EASU then RCAS design. No AMD source or coefficients copied; the original `upscale_probe.comp` only verifies compute shader compilation and resource interface, and does not implement FSR.

- [PS Vita Open SDK Specification v1.1, pp. 5–6](https://yifan.lu/images/2015/05/specifications.pdf) and [Arm ELF ABI (AAELF32)](https://github.com/ARM-software/abi-aa/blob/main/aaelf32/aaelf32.rst): relocation operation and branch encoding facts; independent bounded Thumb BL relocation and synthetic tests. The older spec does not establish compact record types 3–9 or justify changing current short-entry bitfields; BLX remains rejected. No third-party implementation imported.

- [GPUOpen FidelityFX-FSR 1.0](https://github.com/GPUOpen-Effects/FidelityFX-FSR/blob/master/ffx-fsr/ffx_fsr1.h): published EASU and RCAS mathematical equations and filter topology; original scalar GLSL with explicit texel addressing, separate loops and full-precision divisions, no upstream source or headers copied. Exact parity with AMD approximation/FP16 paths not established. Test uses original SceDisplay fixture and independent scalar reference values.

- [Princess-of-Sleeping/psp2rela](https://github.com/Princess-of-Sleeping/psp2rela) (MIT): compact relocation record bit widths, previous-record state and original segment address rebasing documented by its reverse engineering. Independent C++ cursor parser with byte extraction, explicit range checks and original mixed/negative fixtures; no implementation, struct definitions or third-party test binaries copied. Zero-delta packed words and ambiguous original VAs are rejected conservatively.

- ARM TPIDRURO semantics and Vita user TLS template location: [VitaSDK ThreadMgr API](https://docs.vitasdk.org/group__SceThreadMgrUser.html), [Arm ABI TLS addenda](https://github.com/ARM-software/abi-aa/blob/main/addenda32/addenda32.rst), [Vita3K thread implementation](https://github.com/Vita3K/Vita3K/blob/master/vita3k/kernel/src/thread.cpp) consulted only for the observed user-thread-pointer layout (initialized user template at TPIDRURO). Original emitter/allocator and tests; no kernel private slots, dynamic TLS, relocations or external source copied.

- VitaSDK public [NID database](https://github.com/vitasdk/vita-headers/tree/master/db/360) and public ctrl/gxm/audioout headers: verified names, integer and pointer signatures, Q15 volume range and queued-frame return semantics. Original bounded HLE implementations and expanded stress fixture; no third-party implementation copied.

- [AAELF32](https://github.com/ARM-software/abi-aa/blob/main/aaelf32/aaelf32.rst): relocation arithmetic, immediate-field masks and signed/unsigned ranges for ABS8/ABS16, PREL31, Thumb B.W and PC-relative ARM/Thumb MOVW/MOVT. Original checked patching and positive/rejection fixtures; unsupported interworking veneers and dynamic relocation types still reject.

- VitaSDK [GXM public header](https://github.com/vitasdk/vita-headers/blob/master/include/psp2/gxm.h): numeric formats U4U4U4U4 and U1U5U5U5, ABGR/ARGB swizzle definitions. Original packed pixel decoding and independently constructed channel fixtures across linear, swizzled and tiled layouts. No copied implementation.

- VitaSDK public [SceLibKernel NIDs](https://github.com/vitasdk/vita-headers/blob/master/db/360/SceLibKernel.yml), [SceIofilemgr NIDs](https://github.com/vitasdk/vita-headers/blob/master/db/360/SceIofilemgr.yml) and public io/fcntl.h: bounded synchronous rename/rmdir ABI and required low-level option-block sizes. Independent HLE wrappers and mount/path rejection tests; no implementation copied.

- Armv7-A A32/T32 MLS architectural semantics: multiply then subtract modulo 2^32, no NZCV updates. Original encodings tested in native emitted-code fixtures, plus a fixed original ELF compared against a3f0944 in CI. No claim of retail frequency.

- [Vita3K IO reference](https://github.com/Vita3K/Vita3K/blob/master/vita3k/io/src/io.cpp): observed device alias semantics, including `app0:relative` and `app0:/relative`, title-scoped application mount and private savedata. Independent path normalization and original regression tests; no source implementation copied.

- Vita3K Android archive installer (https://github.com/Vita3K/Vita3K/blob/master/vita3k/android/jni/native_install.cpp): reference only for package-install workflow. Independent ZIP/VPK/7z import, Apache Commons Compress 1.28.0 and XZ for Java 1.10. No Vita3K GPL source copied, no license handling or protected-content decryption implemented.

- ARM ARMv7-A/R instruction reference, VMOV immediate and Thumb modified immediates: https://support.arm.com/documentation/ddi0406/c/ . Original Thumb fixture assembled independently; no retail instructions or source copied.

- TLS export record field widths and layout consulted as format documentation only: [PS Vita module info](https://reverseengineering.wiki/index.php/Format%3APS_Vita_module_info), [PRX File Format](https://www.psdevwiki.com/vita/PRX_File_Format). Original implementation and fixtures; no third-party source copied. Exact cross-module TLS import ABI remains unverified.

- PR #5: [PRX2 export table layout](https://www.psdevwiki.com/vita/PRX_File_Format) consulted to separate u16 variable/TLS counts from hash/alternate-set metadata. [VitaSDK vita-headers c00157c2](https://github.com/vitasdk/vita-headers/tree/c00157c2abd6dfa05c126e7f2f4efb29e8431ba6/db/360) public ABI metadata only (MIT; copyright 2017 vitasdk). Generated NID labels include upstream license in the APK. No third-party emulator implementation copied.

- PRX2 variable reference-table metadata: [VitaLoaderRedux format research](https://github.com/CreepNT/VitaLoaderRedux/tree/master/src/main/java/vitaloaderredux/arm_relocation) studied for record widths, length and segment fields; original C++ parser reuses Pitaya's existing relocation writer. [VitaSDK NIDs](https://github.com/vitasdk/vita-headers) identify __stack_chk_guard. No code copied.

- PR #7 reviewed [PRX2 export and import field layout](https://www.psdevwiki.com/vita/PRX_File_Format), [VitaLoaderRedux ILibent format notes](https://github.com/CreepNT/VitaLoaderRedux/blob/master/src/main/java/vitaloaderredux/scetypes/ILibent.java), and [VitaSDK sce-elf-defs.h](https://github.com/vitasdk/vita-toolchain/blob/master/src/sce-elf-defs.h). Original validator, fixtures and graph scheduling; no source copied. Hash metadata layout is documented, but no new hash/alternate-set algorithm claimed.

- PR #8: [VitaSDK process parameter layouts](https://github.com/vitasdk/vita-toolchain/blob/master/src/sce-elf-defs.h), [pinned public SceLibc database](https://github.com/vitasdk/vita-headers/blob/c00157c2abd6dfa05c126e7f2f4efb29e8431ba6/db/360/SceLibc.yml), [Vita3K public NID metadata](https://github.com/Vita3K/Vita3K/blob/master/vita3k/nids/include/nids/nids.inc) and [public process parameter research](https://github.com/Vita3K/Vita3K/blob/master/vita3k/kernel/src/kernel.cpp) studied for ABI facts only. __sce_libcparam is not found in the pinned VitaSDK database. SHA-256 uses FIPS 180-4 standard constants and original implementation/test vectors. No third-party code copied.

- PR #9: [VitaSDK public ScePerf ABI names](https://github.com/vitasdk/vita-headers/blob/c00157c2abd6dfa05c126e7f2f4efb29e8431ba6/db/360/ScePerf.yml) and [Vita3K ScePerf ABI research](https://github.com/Vita3K/Vita3K/blob/master/vita3k/modules/ScePerf/ScePerf.cpp) consulted only for the pointer-to-flag contract; original guest relocation/storage implementation and fixtures. No code copied.

- PR #10: ARMv7 A32 data-processing SUB instruction fields and flag semantics, [VitaLoaderRedux MAINEXPORT metadata](https://github.com/CreepNT/VitaLoaderRedux/blob/master/src/main/java/vitaloaderredux/scetypes/ILibent.java) for module_start NID, [VitaSDK module info](https://github.com/vitasdk/vita-toolchain/blob/master/src/sce-elf-defs.h) for header RVA. Original decoder and fixture code.

- Module-info version offsets: [public SceModuleInfo layout research](https://github.com/CreepNT/VitaLoaderRedux/blob/master/src/main/java/vitaloaderredux/scetypes/SceModuleInfo.java); original parser and v2/v3 fixtures, not copied implementation.

- [Vita3K public loader lifecycle behavior](https://github.com/Vita3K/Vita3K/blob/master/vita3k/kernel/src/load_self.cpp) establishes precedence of explicit module_start export over header RVA. Original validation/selection and fixtures; no implementation copied.

- PR #11: [VitaSDK public work-area size and attributes](https://github.com/vitasdk/vita-headers/blob/c00157c2abd6dfa05c126e7f2f4efb29e8431ba6/include/psp2common/kernel/threadmgr.h), [NIDs](https://github.com/vitasdk/vita-headers/blob/c00157c2abd6dfa05c126e7f2f4efb29e8431ba6/db/360/SceLibKernel.yml), [public reverse-engineered work-area field offsets](https://github.com/Vita3K/Vita3K/blob/master/vita3k/kernel/include/kernel/types.h). Original implementation; no copied code.

- Process and I/O ABI: [VitaSDK thread manager](https://docs.vitasdk.org/group__SceThreadMgrUser.html), [process manager](https://docs.vitasdk.org/group__SceProcessmgrUser.html), [file control](https://docs.vitasdk.org/group__SceFcntlUser.html), pinned public 3.60 NID database. Original implementations and fixtures; no game content committed.

- ARM exclusive access and PC operands: [ARMv7-A/R LDREX](https://support.arm.com/documentation/ddi0406/c/Application-Level-Architecture/Instruction-Details/Alphabetical-list-of-instructions/LDREX), [exclusive access restrictions](https://support.arm.com/documentation/ddi0406/c/Application-Level-Architecture/Application-Level-Memory-Model/Synchronization-and-semaphores/Load-Exclusive-and-Store-Exclusive-usage-restrictions). Original word-sized interpreter/AOT semantics and synthetic instructions. Hashed store epochs invalidate overlapping interpreter/AOT stores; HLE boundaries conservatively invalidate reservations, but concurrent HLE direct memory accesses are not yet unified with this monitor. Byte/half/double exclusive and full Vita scheduling are not implemented.

- Fios user-library NIDs: [VitaSDK 3.60 database](https://github.com/vitasdk/vita-headers/blob/c00157c2abd6dfa05c126e7f2f4efb29e8431ba6/db/360/SceDriverUser.yml). ABI argument order checked against [Vita3K SceFios2User exports](https://github.com/Vita3K/Vita3K/blob/418c5bb0622f4e86fa7187699df42fa2bdd7517f/vita3k/modules/SceDriverUser/SceFios2User.cpp); original isolated-namespace implementation and synthetic fixtures, no copied code.

- [VitaSDK process manager declaration](https://docs.vitasdk.org/group__SceProcessmgrUser.html): sceKernelGetProcessParam(void) returns const void*. Existing validated process metadata parser supplies the guest address.

- [VitaSDK Processmgr](https://github.com/vitasdk/vita-headers/blob/c00157c2abd6dfa05c126e7f2f4efb29e8431ba6/include/psp2/kernel/processmgr.h), [RTC](https://github.com/vitasdk/vita-headers/blob/c00157c2abd6dfa05c126e7f2f4efb29e8431ba6/include/psp2/rtc.h), [Sysmem](https://docs.vitasdk.org/group__SceSysmemUser.html), [CLib](https://docs.vitasdk.org/group__SceCLibUser.html): documented ABI and NID database; original bounded implementations and tests.

- [Vita3K process ABI signatures](https://github.com/Vita3K/Vita3K/blob/418c5bb0622f4e86fa7187699df42fa2bdd7517f/vita3k/modules/SceProcessmgr/SceProcessmgr.cpp), [guest tm layout](https://github.com/Vita3K/Vita3K/blob/418c5bb0622f4e86fa7187699df42fa2bdd7517f/vita3k/rtc/include/rtc/rtc.h), [thread signal signatures](https://github.com/Vita3K/Vita3K/blob/418c5bb0622f4e86fa7187699df42fa2bdd7517f/vita3k/modules/SceKernelThreadMgr/SceThreadmgr.cpp): ABI reference only, original chrono conversion and condition-variable implementation.

- [VitaSDK mutex API](https://github.com/vitasdk/vita-headers/blob/c00157c2abd6dfa05c126e7f2f4efb29e8431ba6/include/psp2/kernel/threadmgr/mutex.h) and [kernel errors](https://github.com/vitasdk/vita-headers/blob/c00157c2abd6dfa05c126e7f2f4efb29e8431ba6/include/psp2/kernel/error.h): public signatures and return values.

- [VitaSDK SceUlobjMgr API](https://github.com/vitasdk/vita-headers/blob/c00157c2abd6dfa05c126e7f2f4efb29e8431ba6/include/psp2/ulobjmgr.h) and [NIDs](https://github.com/vitasdk/vita-headers/blob/c00157c2abd6dfa05c126e7f2f4efb29e8431ba6/db/360/SceUlobjMgr.yml): FW 3.60 revision validation (minimum 0x01800000 and nonzero low 16 bits, no persistent state). Original implementation; no firmware code copied.

## Static-port architecture comparison (2026-12-08)
- [God of War Collection Android runtime ABI](https://github.com/luisxl15/GOD-OF-WAR-HD-COLLECTION-ANDROID-PORT/blob/1d243df75d9a406f18f63d7c7115c6d98190de7a/runtime/arm/arc_abi.h) and [module build](https://github.com/luisxl15/GOD-OF-WAR-HD-COLLECTION-ANDROID-PORT/blob/1d243df75d9a406f18f63d7c7115c6d98190de7a/scripts/build-android-modules.sh): module-specific native libraries and CPU register ABI. Separate VitaRT repository was inaccessible (404); no confirmed permissive license on the Android port. Architecture study only, no code imported.
- [Soul Sacrifice Delta decisions](https://github.com/vita-recomps/ss-delta/blob/main/docs/decisions.md): AOT for game and firmware modules, runtime services and persistent pipeline cache. Do not incorporate its Vita3K-derived code.
- [vitarecomp](https://github.com/sp00nznet/vitarecomp): independent MIT-licensed toolkit, module analysis and native compilation; reference only, not vendored.
Implementation uses PitayaNative's existing AOT VFP fixture and ARM register semantics, not third-party implementation.

- [VitaSDK AppUtil ABI](https://github.com/vitasdk/vita-headers/blob/c00157c2abd6dfa05c126e7f2f4efb29e8431ba6/include/psp2/apputil.h), [system parameters](https://github.com/vitasdk/vita-headers/blob/c00157c2abd6dfa05c126e7f2f4efb29e8431ba6/include/psp2/system_param.h), [NIDs](https://github.com/vitasdk/vita-headers/blob/c00157c2abd6dfa05c126e7f2f4efb29e8431ba6/db/360/SceAppUtil.yml): declarations, documented initialization and error constants only. Original offline implementation.

- [VitaSDK sysmodule IDs and ABI](https://github.com/vitasdk/vita-headers/blob/c00157c2abd6dfa05c126e7f2f4efb29e8431ba6/include/psp2/sysmodule.h), [NP manager ABI](https://github.com/vitasdk/vita-headers/blob/c00157c2abd6dfa05c126e7f2f4efb29e8431ba6/include/psp2/np/mgr.h), [NP structures](https://github.com/vitasdk/vita-headers/blob/c00157c2abd6dfa05c126e7f2f4efb29e8431ba6/include/psp2/np/common.h), [NP NIDs](https://github.com/vitasdk/vita-headers/blob/c00157c2abd6dfa05c126e7f2f4efb29e8431ba6/db/360/SceNpManager.yml). [Vita3K NP service state enum](https://github.com/Vita3K/Vita3K/blob/418c5bb0622f4e86fa7187699df42fa2bdd7517f/vita3k/np/include/np/state.h) and [error values and signatures](https://github.com/Vita3K/Vita3K/blob/418c5bb0622f4e86fa7187699df42fa2bdd7517f/vita3k/modules/SceNpManager/SceNpManager.cpp) consulted for ABI only; no code incorporated. Original offline state machine and tests.

## Additional graphics compiler research (2026-12-08)
- [Project Nativ USSE ISA documentation](https://github.com/TheLostPantheon/nativ/blob/main/docs/usse-isa.md), sections 2.2–2.3, 2.8, 2.12, 3.4, 3.7–3.8: register aliasing, float pack, vector dot and repeat semantics. GPL-2.0-or-later project; consult public architecture facts only, no code copied. [Shader compiler design](https://github.com/TheLostPantheon/nativ/blob/main/docs/shader-compiler.md) describes planned IR/SSA and separate interpreter comparison, not a completed compiler.
- [OpenShaccCg](https://github.com/frangarcj/open-shacccg), MIT: independent GXP inspection and differential corpus approach, primarily SPIR-V-to-GXP direction, not a drop-in GXP translator.
- [SS Delta D12](https://github.com/vita-recomps/ss-delta/blob/main/docs/decisions.md): draw-state-dependent shader hints and cache/pipeline separation; uses Vita3K fork. No GPL implementation incorporated.

- [Nativ USSE ISA](https://github.com/TheLostPantheon/nativ/blob/main/docs/usse-isa.md), sections 1.12, 2.2–2.7, 3.8–3.9, 3.18 and 4.2: nondependent texture input, register ROM, VTST predicate, KILL and output packing architecture only. [ScarletNX Vita limits](https://scarletnx.github.io/manual/snx/platforms/vita/README/limits.html): survey and test shader families and record draw-time hints separately. No third-party implementation copied.

## Ahead-of-time shader preparation
- [De Santa / God of War HD Collection build](https://github.com/luisxl15/GOD-OF-WAR-HD-COLLECTION/blob/main/docs/BUILD.md), [offline cache tool](https://github.com/luisxl15/GOD-OF-WAR-HD-COLLECTION/blob/main/tools/usse_build_cache.py), [Android runtime build](https://github.com/luisxl15/GOD-OF-WAR-HD-COLLECTION-ANDROID-PORT/blob/main/scripts/build-android-runtime.sh): architecture reference only; offline shader translation, content-keyed cache, and SPIRV-Tools. Internal translator inaccessible; no source reused. Our cache retains its own schema, exact program key validation, bounded allocation, and private storage.
- [Nativ USSE ISA notes](https://github.com/TheLostPantheon/nativ/blob/main/docs/usse-isa.md), sections 2.1–2.11, 3.1–3.3, 3.8–3.9, 3.13–3.18: architecture facts consulted for original per-lane register tracking and structured discard; no external implementation copied.

- [ScarletNX USSE ISA](https://scarletnx.github.io/manual/usse/) and [VTST encoding](https://scarletnx.github.io/manual/usse/VTST.html): public instruction field documentation consulted to identify unspecified bit 54; no GPL implementation copied. [Nativ architecture](https://github.com/TheLostPantheon/nativ/blob/main/docs/architecture.md): software-reference/GPU comparison architecture for subsequent correctness work.

- [VitaSDK user module manager](https://docs.vitasdk.org/group__SceModulemgrUser.html): six-argument module-load/start ABI and module option metadata. [Nativ USSE ISA](https://github.com/TheLostPantheon/nativ/blob/main/docs/usse-isa.md), sections 2.2, 2.6–2.7, 3.2, 3.9, 3.13, 3.16: forward branch offsets, immediate operands, derivatives and explicit Grad sample semantics. [ScarletNX USSE instruction index](https://scarletnx.github.io/manual/usse/): architectural reference. Original code, no source copied.
