# Pitaya Native — engine status, 2026-12-07

No commercial game or dump used. Native Linux ARM64 CTest, Android ARM64 packaging and x86_64 Android emulator execution are separate evidence. No physical Adreno 610 measurement.

## Folder and module continuation from 624e128 — 2026-12-07

- Baseline 624e128: [ARM64](https://github.com/diogoteste45/PitayaNative/actions/runs/47857189264/job/146761218935), [desktop](https://github.com/diogoteste45/PitayaNative/actions/runs/47857189238/job/146761218796), [Android](https://github.com/diogoteste45/PitayaNative/actions/runs/47857189238/job/146761219410), [standard emulator](https://github.com/diogoteste45/PitayaNative/actions/runs/47857189238/job/146762631196), [SDK host](https://github.com/diogoteste45/PitayaNative/actions/runs/47857189164/job/146761218036), [SDK Android](https://github.com/diogoteste45/PitayaNative/actions/runs/47857189164/job/146762350844), [SDK emulator](https://github.com/diogoteste45/PitayaNative/actions/runs/47857189164/job/146765103982), [pipeline](https://github.com/diogoteste45/PitayaNative/actions/runs/47857189357/job/146761219690), [MLS comparison](https://github.com/diogoteste45/PitayaNative/actions/runs/47857189357/job/146761219034) all passed. Original fixed MLS fixture 3/4 decoded lifted → 5/5; not retail-game coverage. [Validated APK](https://github.com/diogoteste45/PitayaNative/actions/runs/47857189164/artifacts/16075439319).
- 606324f: register SAF tree URI and document ID, read SFO metadata, keep data in original folder, bounded temporary eboot/modules only. Legacy VPK local-copy path retained. State shows imported/analyzed/revoked; compiled and playable explicitly false.
- b8e3880: title-specific app0:/ and ux0:/app/ path routing, case-insensitive local path resolution, traversal and read-only rejection. [ARM64](https://github.com/diogoteste45/PitayaNative/actions/runs/47858402301) passed; Android libc++ rejected non-const filesystem iterator references in [failed job](https://github.com/diogoteste45/PitayaNative/actions/runs/47858402469/job/146765517031). Fixed 2545b60; [Android packaging](https://github.com/diogoteste45/PitayaNative/actions/runs/47859012916/job/146767714214) passed.
- 5a6a559/251bf2b: classify exact imported library/function NID against executable exports in optional plaintext SUPRX, distinguish internal HLE/stub, missing, ambiguous and external candidate. No guarantee of linking or execution. Initial TSV shell syntax error [job](https://github.com/diogoteste45/PitayaNative/actions/runs/47858709842/job/146766621026), fixed 6b0ccc0; [pipeline](https://github.com/diogoteste45/PitayaNative/actions/runs/47859285138/job/146768683054) and [ARM64](https://github.com/diogoteste45/PitayaNative/actions/runs/47859284898/job/146768681826) passed. Gate unchanged; optional module count <=7, total input <=64 MiB, flat release assets only.
- da87279/5179f3f: original complete folder Android instrumentation, non-exported debug fixture content provider, SAF descriptor open/read/seek/close and regular-file fstat through HLE; no actual game executed. Test intentionally does not assert persisted picker grant because fixture provider is in same app. Real DocumentsUI grant and physical-device access remain unverified. Directory enumeration/stat for SAF directories remain unsupported; local native path backend supports directory iteration.
- 0f795e6: additional CI full-folder SCE import/export pair, synthetic SFO/data and PFS-presence marker; tests sanitized compatibility output and ARM64 library build, not execution on Android. [Pipeline](https://github.com/diogoteste45/PitayaNative/actions/runs/47859918095), [Build](https://github.com/diogoteste45/PitayaNative/actions/runs/47859918030), [SDK](https://github.com/diogoteste45/PitayaNative/actions/runs/47859918059), [ARM64](https://github.com/diogoteste45/PitayaNative/actions/runs/47859918210). Check exact job conclusions before claiming latest revision validated.

No commercial game data was supplied, uploaded or executed. No new Adreno 610 performance claim. General guest runtime, dynamic module initializers/TLS, SAF directory operations, robust external-provider timeouts, PFS/decryption and actual game launch remain incomplete.

## Same-repository continuation from 8d228a2 — 2026-12-07

Production workflows are manual, private-only, and do not execute a commercial guest. No commercial input was supplied or used. [GAME_BUILD](GAME_BUILD.md) gives exact phone steps.

| Revision | Evidence |
|---|---|
| 8d228a2 baseline | [Build](https://github.com/diogoteste45/PitayaNative/actions/runs/47845712626), [SDK](https://github.com/diogoteste45/PitayaNative/actions/runs/47845712599), [ARM64](https://github.com/diogoteste45/PitayaNative/actions/runs/47845712660), [synthetic pipeline](https://github.com/diogoteste45/PitayaNative/actions/runs/47845712873) all completed green. |
| 79288b5 | Removed external private templates; integrated ingest/report/recompile with event and live API privacy checks. [Synthetic job](https://github.com/diogoteste45/PitayaNative/actions/runs/47847948047/job/146728653853) passed. |
| 1a55299 / 56dd29a | Single-module TLS init/zero fill, separate worker TLS, A32 TPIDRURO read, guest instruction/time watchdog, bounded fault report and Android static report export. [ARM64 TLS](https://github.com/diogoteste45/PitayaNative/actions/runs/47848330644/job/146730026445), [ARM64 watchdog](https://github.com/diogoteste45/PitayaNative/actions/runs/47848595134/job/146730978164), [SDK emulator](https://github.com/diogoteste45/PitayaNative/actions/runs/47848595047/job/146733878253) green. |
| 58987d6 | Typed USSE rejection, no raw shader dumps, static SDK compatibility artifact. [SDK host](https://github.com/diogoteste45/PitayaNative/actions/runs/47848855619/job/146731853993), [SDK emulator](https://github.com/diogoteste45/PitayaNative/actions/runs/47848855619/job/146734499742), [Build](https://github.com/diogoteste45/PitayaNative/actions/runs/47848855296), [ARM64](https://github.com/diogoteste45/PitayaNative/actions/runs/47848855351), [pipeline](https://github.com/diogoteste45/PitayaNative/actions/runs/47848855215) green. [Validated SDK ARM64 APK](https://github.com/diogoteste45/PitayaNative/actions/runs/47848855619/artifacts/16072817799). |
| 25df176 → 9bd8d72 | Source guard initially rejected the existing research-only gitlink. Corrected explicit allowlist, not binary rejection. [Corrected synthetic job](https://github.com/diogoteste45/PitayaNative/actions/runs/47849700678/job/146734808987) passed event-private, live API-private, tracked .bin and disguised .cpp index-blob rejection. |
| 45c2e86 / 4840116 / ab6b126 | Actual GXM texture getters, controller sampling-mode getter, audio gain and remaining frames, abs/labs, checked additional ARM/Thumb relocations, T32 TPIDRURO and thread TLS slot API. [Native](https://github.com/diogoteste45/PitayaNative/actions/runs/47849869139/job/146735384639), [relocation native](https://github.com/diogoteste45/PitayaNative/actions/runs/47850179842/job/146736477735), [Thumb TLS native](https://github.com/diogoteste45/PitayaNative/actions/runs/47850435113/job/146737380600) and SDK host jobs green. |
| ae5503a | Shared production ingestion tested through an isolated local synthetic release adapter including digest mismatch, privacy rejection and report-only / library build. [Pipeline job](https://github.com/diogoteste45/PitayaNative/actions/runs/47850793803/job/146738610921) green; [SDK host](https://github.com/diogoteste45/PitayaNative/actions/runs/47850793592/job/146738610920) 14/14 + import 1/1 green. Real private release not accessed. |
| c7a2b40 | Android-specific watchdog/TLS probe, explicit missing NID before infinite loop, expected fault PC/thread/NID. [Build](https://github.com/diogoteste45/PitayaNative/actions/runs/47851620940), [SDK](https://github.com/diogoteste45/PitayaNative/actions/runs/47851620799), [ARM64](https://github.com/diogoteste45/PitayaNative/actions/runs/47851621058), [pipeline](https://github.com/diogoteste45/PitayaNative/actions/runs/47851621001): check exact completed job conclusions before claiming verification. |

Latest observed static counts (ae5503a SDK host): 784/784 assembly, 137/137 ABI C, 216/216 expanded C stress reachable decoded/lifted; zero blocked targets and CFG truncation in these fixtures. Five embedded GXP translated, zero failed. These are CFG lower bounds, not full executable or ISA coverage. Observed HLE frequencies: 18 each GXM begin/draw/end/queue, 14 each shader registration/sync creation, 12 each uniform APIs, 9 each several thread/semaphore APIs, 7 audio output. Missing NID only intentional 0xDEADBEEF; no observed unsupported instruction or USSE class in successful homebrew logs. New HLE additions were targeted to frequent families, not invented missing commercial NIDs. No new comprehensive SceAppUtil/libm support. No native signal/driver deadlock recovery or general continuous guest runtime.

## Historical continuation — 2026-12-07 (code ea0ecf7)

| Item | Evidence and remaining limits |
|---|---|
| Starting revision 3866e65f | Native [ARM64](https://github.com/diogoteste45/PitayaNative/actions/runs/47815129751/job/146615241113), [desktop](https://github.com/diogoteste45/PitayaNative/actions/runs/47815129710/job/146615239230), [Android packaging](https://github.com/diogoteste45/PitayaNative/actions/runs/47815129710/job/146615239511) and [standard emulator](https://github.com/diogoteste45/PitayaNative/actions/runs/47815129710/job/146616537536) passed. [SDK host](https://github.com/diogoteste45/PitayaNative/actions/runs/47815129716/job/146615239440) and [SDK APK packaging](https://github.com/diogoteste45/PitayaNative/actions/runs/47815129716/job/146615982586) passed; [SDK emulator](https://github.com/diogoteste45/PitayaNative/actions/runs/47815129716/job/146617073496) failed sine audio. Do not call the entire revision green. |
| FSR 1.0 | 803c909: two actual Vulkan compute dispatches, EASU + RCAS over 480×272 SceDisplay guest framebuffer → 960×544. [Android test artifact](https://github.com/diogoteste45/PitayaNative/actions/runs/47816639512/artifacts/16058643328) records maximum absolute channel error 0/255 (limit 2), including final presentation. That run failed separately on audio. Profile switch defaults off, and profile test launches diagnostic. Not full GXM render graph or AMD bit-exact conformance. |
| Driver | efee571: trusted app-private ELF64 .so, instance/device function table, initialization exception fallback, actual GPU/API/driver/vendor/device logging. [Standard emulator](https://github.com/diogoteste45/PitayaNative/actions/runs/47816956077/job/146622630182) succeeded including invalid-driver fallback. No valid Turnip binary/Adreno validation; native process crashes in untrusted drivers cannot be caught by C++ exception fallback. |
| Loader | ea549fd: compact 3–9, corrected format 0 secondary fields, checked cursor and segment-relative resolution, malformed fixtures; [ARM64](https://github.com/diogoteste45/PitayaNative/actions/runs/47817250662/job/146622448758) and [SDK host](https://github.com/diogoteste45/PitayaNative/actions/runs/47817250670/job/146622449115) green. Multimodule lifecycle, TLS and other relocation semantics remain limited. |
| Stress sample | 28c0bfa initially failed pre-indexed STR; bd66eab adds A32 immediate pre/post-indexed word/byte transfers and native regression. [ea0ecf7 SDK host](https://github.com/diogoteste45/PitayaNative/actions/runs/47818607316/job/146627030737) 14/14 SDK + 1/1 import green, worker result 0, PCM 128 samples, original C files use input/touch, thread and texture APIs. Not commercial game execution. |
| Diagnostics and perf | 2329a8a adds counters/timings, dc81b34 adds native 200-entry ring, module history and ZIP metadata, ea0ecf7 fixes JNI naming and short AAudio drain. [ARM64](https://github.com/diogoteste45/PitayaNative/actions/runs/47818607289/job/146627030767) and [desktop](https://github.com/diogoteste45/PitayaNative/actions/runs/47818607114/job/146627030197) green; both Android emulators subsequently green; see exact jobs below. |
| Final APK | ea0ecf7: all three workflows green, including 20/20 SDK emulator tests, no failures or skips. [Verified ARM64 SDK APK](https://github.com/diogoteste45/PitayaNative/actions/runs/47818607316/artifacts/16058183481). Later GXM FSR + oracle/fallback tests need their own exact-SHA confirmation. |

### Complete green code revision ea0ecf7 — exact jobs

| Job | Result |
|---|---|
| [Linux ARM64](https://github.com/diogoteste45/PitayaNative/actions/runs/47818607289/job/146627030767) | Success |
| [Desktop CTest + SPIR-V](https://github.com/diogoteste45/PitayaNative/actions/runs/47818607114/job/146627030197) | Success |
| [Standard Android ARM64 package](https://github.com/diogoteste45/PitayaNative/actions/runs/47818607114/job/146627029843) | Success |
| [Standard Android x86_64 emulator](https://github.com/diogoteste45/PitayaNative/actions/runs/47818607114/job/146628547780) | Success |
| [VitaSDK host](https://github.com/diogoteste45/PitayaNative/actions/runs/47818607316/job/146627030737) | Success, 14 SDK + 1 import |
| [SDK Android ARM64 package](https://github.com/diogoteste45/PitayaNative/actions/runs/47818607316/job/146627795192) | Success |
| [SDK Android x86_64 emulator](https://github.com/diogoteste45/PitayaNative/actions/runs/47818607316/job/146629116714) | Success, 20/20, no failures/skips |

[APK](https://github.com/diogoteste45/PitayaNative/actions/runs/47818607316/artifacts/16058183481) · [Instrumentation XML and logs](https://github.com/diogoteste45/PitayaNative/actions/runs/47818607316/artifacts/16058423339). Test names include guestSineAudioDrain, fsrFinalFramebufferReference, invalidCustomDriverFallsBackToSystem, nativeSnapshotRecordsActualFixture and exportHasReports. GPU = SwiftShader Device (Subzero), Vulkan API 1.3.0, driverVersion 0x1400000. No physical Adreno test.

### Fully green follow-up e921e8c (GXM FSR)
 
| Job | Result |
|---|---|
| [Linux ARM64](https://github.com/diogoteste45/PitayaNative/actions/runs/47819776008/job/146630998991) | Success |
| [Desktop](https://github.com/diogoteste45/PitayaNative/actions/runs/47819776010/job/146630999887) | Success |
| [Standard Android ARM64 package](https://github.com/diogoteste45/PitayaNative/actions/runs/47819776010/job/146630999146) | Success |
| [Standard Android x86_64 emulator](https://github.com/diogoteste45/PitayaNative/actions/runs/47819776010/job/146631959952) | Success |
| [VitaSDK host](https://github.com/diogoteste45/PitayaNative/actions/runs/47819775948/job/146630999223) | Success |
| [SDK Android ARM64 package](https://github.com/diogoteste45/PitayaNative/actions/runs/47819775948/job/146631872646) | Success |
| [SDK Android x86_64 emulator](https://github.com/diogoteste45/PitayaNative/actions/runs/47819775948/job/146633147547) | Success, 21 tests |

[Verified ARM64 SDK APK](https://github.com/diogoteste45/PitayaNative/actions/runs/47819775948/artifacts/16059058637) · [SDK instrumentation logs/XML](https://github.com/diogoteste45/PitayaNative/actions/runs/47819775948/artifacts/16058564491). Actual log: `FSR EASU + RCAS GXM offscreen frame verified and presented`. 2 draws, 2 compute dispatches, 9 barrier calls, one 16-byte texture upload. The 480×272 SceDisplay → 960×544 reference still has maximum channel error 0/255 (limit 2), and now 10 rather than 11 explicit barrier calls. No general multi-draw/continuous renderer claim.

04a7f07 adds a reproducible scalar horizontal-edge CPU oracle plus an ELF-without-Vulkan-exports fallback case. Its [desktop](https://github.com/diogoteste45/PitayaNative/actions/runs/47820250133/job/146632610053) and [standard Android emulator](https://github.com/diogoteste45/PitayaNative/actions/runs/47820250133/job/146634151574) completed successfully. Subsequent 568dbfa adds Vulkan driverName/driverInfo lookup through optional properties2; all-job results for that revision must be checked separately. A valid custom Turnip on physical Android is still unverified.

### Observed instruction/NID frequency, sorted (ea0ecf7)

Source: [SDK host log](https://github.com/diogoteste45/PitayaNative/actions/runs/47818607316/job/146627030737), [coverage artifact](https://github.com/diogoteste45/PitayaNative/actions/runs/47818607316/artifacts/16059303043), [frequency artifact](https://github.com/diogoteste45/PitayaNative/actions/runs/47818607316/artifacts/16058639719).

- Missing NIDs: 1 × 0xDEADBEEF (intentional synthetic fixture only).
- Unsupported instructions/USSE: none observed in successful fixture logs.
- Static instruction census: assembly 784/785 (99.87%), ABI C 137/138 (99.28%), new multi-file C stress 169/170 (99.41%). Each has one unreachable initial NOP at 0x81000000; no unexpected decoded addresses/widths. This is fixture coverage, not coverage of the ARM ISA or of retail software.
- Previous failed stress run [47817546035](https://github.com/diogoteste45/PitayaNative/actions/runs/47817546035): 1 × unsupported STR writeback. Corrected and independently retested.
- Most frequent observed HLE calls: 18 each sceGxmBeginScene, sceGxmDisplayQueueAddEntry, sceGxmDraw, sceGxmEndScene; 14 each sceGxmShaderPatcherRegisterProgram, sceGxmSyncObjectCreate; 12 each sceGxmSetUniformDataF, sceGxmSetVertexDefaultUniformBuffer; 9 each create/wait sema and create/delete/exit/start/wait thread; 7 sceAudioOutOutput. Full sorted report in linked artifact.

The following older sections are historical; the current table supersedes earlier statements about unimplemented FSR, custom-driver fallback and compact relocations.

## Verified evidence

- Baseline 67cd111a: [SDK](https://github.com/diogoteste45/PitayaNative/actions/runs/47808676932), [Build](https://github.com/diogoteste45/PitayaNative/actions/runs/47808677026), [ARM64](https://github.com/diogoteste45/PitayaNative/actions/runs/47808676949) all green; 13 Android tests including static depth cube.
- Rotating cube 3828da89: [SDK](https://github.com/diogoteste45/PitayaNative/actions/runs/47811658873), [Build](https://github.com/diogoteste45/PitayaNative/actions/runs/47811659025), [ARM64](https://github.com/diogoteste45/PitayaNative/actions/runs/47811658978) all green. 14 Android instrumentation tests, including cubeRotationGpuReadback; 8 SDK host tests + 1 import test. [Verified ARM64 SDK APK](https://github.com/diogoteste45/PitayaNative/actions/runs/47811658873/artifacts/16055073327).
- Input and staging 9762eb01: [SDK](https://github.com/diogoteste45/PitayaNative/actions/runs/47812540658) completed green, 11 host SDK tests + 1 import test, Android ARM64 packaging and 15 emulator tests. This revision's separate native ISA regression was red; do not call that entire revision green.
- Code revision 8c1910e3: [ARM64](https://github.com/diogoteste45/PitayaNative/actions/runs/47813706830) 22/22 green, including module-test, isa-test and upscale-plan-test; [Build](https://github.com/diogoteste45/PitayaNative/actions/runs/47813706811) desktop job passed CTest and shader/SPIR-V validation; [SDK](https://github.com/diogoteste45/PitayaNative/actions/runs/47813706896) host job 11/11 + 1/1 green. Android ARM64 packaging and emulator completed green. [Newer fully green ARM64 SDK APK](https://github.com/diogoteste45/PitayaNative/actions/runs/47813706896/artifacts/16057451082).

## Requested continuation

| Step | State | Scope |
|---|---|---|
| 1 Cube and depth | Verified in CI | Original float3/UV GXP matrix fixture, exact supported instruction stream, 64-byte default uniform buffer, 12 guest updates via sceGxmSetUniformDataF and sceGxmSetVertexDefaultUniformBuffer (container 14); translated vertex SPIR-V uses matrix dot products. Host presents a repeating sequence of captured frames with the same pipeline and geometry. Android checks first-frame depth and a second readback differing in >1% pixels. This is bounded captured animation, not a live general guest renderer. Numbered sceGxmSetVertexUniformBuffer and general uniform layouts remain unsupported. |
| 2 APK and cache | Verified snapshot | 3828da89 all three workflows green. Existing persistent translated shader cache and Vulkan pipeline cache retained. |
| 3 PVRTC and staging | Fixture verified | Original PVRTC1 2bpp and 4bpp decoder, power-of-two swizzled base level, RGBA conversion and HLE texture upload route. Native texture-test checks pixel values including interpolation and modulation. No exhaustive external decoder oracle, PVRTC2, mip chains or arbitrary linear layouts. Three fenced staging slots on the graphics queue; Android input diagnostic repeated uploads/readbacks on a reused renderer. Frame presentation still waits queue idle; no throughput claim. |
| 4 Input/audio | Fixture verified | Guest reads one controller button and front touch; neutral red, button green, touch blue. Android events feed snapshots and rerun the original input mode; instrumentation tests press/release and touch/release. Not full controller mapping or continuously running game input. Earlier original SDK sine fixture uses sceAudioOut and AAudio; no physical audio validation. |
| 5 Loader | Partial | Additional plaintext SCE module, fixed disjoint segments, function exports keyed by library/NID, linked import trampoline preserves LR. Native generated fixture invokes library and returns 42. No general module lifecycle, constructors, TLS across modules, variable imports, or verified compact relocation formats 3–9. |
| 6 FSR 1.0 | Scaffold only | Original compute shader resource/bounds probe and dispatch plan; CTest plus SPIR-V validation. Not EASU/RCAS, not dispatched on GPU, not connected to profile or presentation, no reference-image result. |
| 7 Turnip | Pending | System Vulkan only. No custom driver .so selection, isolated loader, fallback test or physical device test. |
| 8 Documentation | Updated | See README, BLOCKERS, PERF, REFERENCES. Verify run status on the exact SHA before labeling any further APK fully green. |

## Coverage — original SDK fixture only

At 8c1910e3, the SDK assembly has 764/765 decoded instructions (99.87%); separate ABI/file fixture 137/138 (99.28%). Independent objdump instruction census; not all ARM ISA coverage or dynamic title coverage. Report lists only intentional synthetic missing NID 0xDEADBEEF, no observed unsupported instruction or USSE word in passing logs. No retail frequency assumptions.

See [research](RESEARCH.md), [references](REFERENCES.md), [blockers](BLOCKERS.md), [performance](PERF.md), [private setup](PRIVATE_BUILD.md).

## Additional CI evidence at session close

- [960684c6 SDK host](https://github.com/diogoteste45/PitayaNative/actions/runs/47814363109): 11/11 + 1/1 green, including independent CPU raster reference comparison of two guest matrices; [ARM64](https://github.com/diogoteste45/PitayaNative/actions/runs/47814363219) 22/22 green.
- [68415143 SDK host](https://github.com/diogoteste45/PitayaNative/actions/runs/47814599173): 13/13 + 1/1 green, including original PVRTC1 2bpp and 4bpp guest texture-init/HLE RGBA pixel tests. SDK assembly census 784/785 (99.87%), ABI fixture 137/138 (99.28%). Android GPU-specific PVRTC instrumentation still needs completed run evidence.
- [5ba02797 SDK](https://github.com/diogoteste45/PitayaNative/actions/runs/47814728216): host completed successfully; adds Android sine PCM write/drain instrumentation, not yet confirmed on Android at this snapshot. The only observed missing NID in the passing fixture reports is the intentional synthetic 0xDEADBEEF.

- 792e8276 additionally implements a bounded Thumb BL relocation and forward/backward/rejection fixtures. Its CI is still pending; compact record formats 3–9 remain incomplete.
