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

2329a8a records [PERF] rows for real Vulkan submissions: draw calls, uploads and byte count, explicit barrier calls, compute dispatches, init/upload CPU time, acquire/command recording, submit/present/queue wait and readback CPU time (microseconds). No GPU timestamp or hardware FPS inference. System-driver path avoids an extra captured-frame copy; resources and staging slots are retained. Standard emulator [47817725251](https://github.com/diogoteste45/PitayaNative/actions/runs/47817725251) passed count assertion for one triangle draw, one 16-byte upload, two explicit barriers and zero compute dispatches. More measured rows are exported by the new SDK emulator job; timings still need retrieval before any numerical speedup claim. Do not reduce required transfer/readback synchronization or queue lifetime waits blindly.

The original 2/4bpp SDK texture-upload fixtures also passed their host-side HLE-to-RGBA pixel assertions in run 47814599173. That is not yet a physical GPU result; Android instrumentation status is separately recorded in STATUS.
