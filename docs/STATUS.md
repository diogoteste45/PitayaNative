# Pitaya Native — engine status, 2026-12-07

No commercial game or dump used. Native Linux ARM64 CTest, Android ARM64 packaging and x86_64 Android emulator execution are separate evidence. No physical Adreno 610 measurement.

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
