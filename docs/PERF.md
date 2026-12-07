# Performance and cache status

No physical Adreno 610 data has been supplied. No FPS, latency, GPU-load or battery gain is claimed.

- Existing pipeline cache validates the Vulkan header, vendor/device and pipeline cache UUID, falls back to an empty cache when creation fails.
- New translated shader cache stores SPIR-V in an app-private directory, keyed by the complete serialized parsed GXP program (version, stage/flags, instructions, parameters, literals, interface and sampler metadata) plus a manually bumped translator schema. 64 direct-mapped slots cap growth; exact key comparison handles collisions. Entry size bounded; checksum and SPIR-V structural sanity checks detect corruption; atomic rename on successful write. On failure retranslate; never use imported/guest-writable directories. Checksums are not cryptographic authentication. Bump schema whenever translation or shader ABI changes, and extend key when specialization inputs are added.
- Native ARM64 test in [47808047464](https://github.com/diogoteste45/PitayaNative/actions/runs/47808047464) passes cold miss/warm hit, corruption fallback and distinct shader keys. SDK mode logs hit/miss counts. No benchmark performed.
- Three lazily allocated staging slots use a per-slot fence, separate upload command submission on the graphics queue and explicit transfer/shader layout barriers. The Android input fixture reuses the texture/renderer and tests five colors/events (including slot reuse) via actual GPU readback. Draw/presentation still waits queue idle, so this is not proof of overlapping rendering or speedup.
- Original PVRTC1 2/4bpp decoder converts compressed input to RGBA8 before upload; native pixel tests verify a bounded subset. The CPU decode cost, memory growth and cache eviction have not been benchmarked.
- Rotating cube uses 12 captured guest matrices and a reused Vulkan pipeline. Timing is a fixture playback interval, not FPS or continuous native guest throughput.

## Next measurements on hardware

Record device Vulkan properties and driver, cold/warm shader cache, CPU translation and pipeline creation time, texture upload bytes/time, fence wait, GPU timestamps where supported and frame pacing. Compare same title/scene and render resolution with thermal conditions recorded. The x86_64 emulator is a correctness test, not an Adreno benchmark.

## FSR / driver

EASU and RCAS are actual independent scalar compute passes for the final SceDisplay framebuffer diagnostic. 480×272 RGBA8 → 960×544 via two images and two dispatches, output compared per channel against a separately evaluated two-color reference (maximum 0 RGBA8 levels, limit 2 in [emulator artifact](https://github.com/diogoteste45/PitayaNative/actions/runs/47816639512/artifacts/16058643328)). Not an AMD conformance result and no general GXM offscreen integration. Frame generation is out of scope. Trusted app-private .so selection and independent dispatch table implemented; invalid-file fallback tested, actual Turnip driver support on Adreno not verified.

## Measured instrumentation

2329a8a records [PERF] rows for real Vulkan submissions: draw calls, uploads and byte count, explicit barrier calls, compute dispatches, init/upload CPU time, acquire/command recording, submit/present/queue wait and readback CPU time (microseconds). No GPU timestamp or hardware FPS inference. System-driver path avoids an extra captured-frame copy; resources and staging slots are retained. Standard emulator [47817725251](https://github.com/diogoteste45/PitayaNative/actions/runs/47817725251) passed count assertion for one triangle draw, one 16-byte upload, two explicit barriers and zero compute dispatches. Exact measured rows from [ea0ecf7 SDK emulator](https://github.com/diogoteste45/PitayaNative/actions/runs/47818607316/job/146629116714) and [retained log/XML](https://github.com/diogoteste45/PitayaNative/actions/runs/47818607316/artifacts/16058423339) are below. Do not reduce required transfer/readback synchronization or queue lifetime waits blindly.

The original 2/4bpp SDK texture-upload fixtures also passed their host-side HLE-to-RGBA pixel assertions in run 47814599173. That is not yet a physical GPU result; Android instrumentation status is separately recorded in STATUS.

## Measured CI snapshot: ea0ecf7, x86_64 Android / SwiftShader

| Frame / mode | Draws | Uploads | Bytes | Barrier calls | Dispatches | Init CPU µs | Cumulative upload CPU µs | Acquire/record CPU µs | Submit/present/wait CPU µs | Readback CPU µs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| Standard textured triangle | 1 | 1 | 16 | 2 | 0 | 53498 | 6469 | 136 | 17247 | 0 |
| SceDisplay, no readback | 1 | 1 | 522240 | 2 | 0 | 37687 | 1828 | 550 | 12542 | 0 |
| Input, initial | 1 | 1 | 522240 | 5 | 0 | 97599 | 10823 | 106 | 22299 | 37570 |
| Input, frame 5 | 1 | 1 | 522240 | 5 | 0 | 97599 | 21373 | 300 | 2860 | 50 |
| Rotating cube, frame 1 | 1 | 1 | 16 | 5 | 0 | 43552 | 480 | 108 | 15868 | 18410 |
| Rotating cube, frame 2 | 1 | 0 | 0 | 3 | 0 | 43552 | 480 | 171 | 4449 | 119 |
| FSR SceDisplay, reference | 1 | 1 | 522240 | 11 | 2 | 192863 | 2896 | 118 | 231456 | 21338 |

Source: log timestamps 12:26:25–12:26:47 UTC. Times are wall-clock CPU intervals, cumulative upload time as named, include emulator/presentation overhead; not GPU timestamps, benchmark medians, or Adreno FPS. Reused cube frame uploads zero bytes and makes only three explicit readback barriers. Input staging reuse has no new buffer allocation after the three slots fill. Measured FSR has 11 explicit barrier calls; e921e8c batches two independent initial image transitions into one vkCmdPipelineBarrier call (expected 10 on identical SceDisplay diagnostic, with unchanged synchronization). New CI will establish observed count. No speedup inferred from the call count alone. No physical device performance claims.

## Measured follow-up: e921e8c, x86_64 Android / SwiftShader

Source: [SDK emulator](https://github.com/diogoteste45/PitayaNative/actions/runs/47819775948/job/146633147547), [logs/XML](https://github.com/diogoteste45/PitayaNative/actions/runs/47819775948/artifacts/16058564491).

| Mode | Draws | Uploads | Bytes | Barrier calls | Dispatches | Init CPU µs | Cumulative upload CPU µs | Acquire/record CPU µs | Submit/present/wait CPU µs | Readback CPU µs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| GXM offscreen FSR | 2 | 1 | 16 | 9 | 2 | 80890 | 1012 | 124 | 197026 | 9886 |
| SceDisplay FSR | 1 | 1 | 522240 | 10 | 2 | 203571 | 5765 | 116 | 210055 | 57520 |
| Cube, reused frame 2 | 1 | 0 | 0 | 3 | 0 | 57094 | 396 | 2385 | 4182 | 33 |

The SceDisplay first-frame explicit barrier count actually fell from 11 to 10, with the same 0/255 maximum channel error (limit 2). GXM quadrant readback passed. Timing variation across CI runners is not a speedup measurement. No GPU timestamp or Adreno performance claims.
