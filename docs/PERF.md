# Performance and cache status

No physical Adreno 610 data has been supplied. No FPS, latency, GPU-load or battery gain is claimed.

- Existing pipeline cache validates the Vulkan header, vendor/device and pipeline cache UUID, falls back to an empty cache when creation fails.
- New translated shader cache stores SPIR-V in an app-private directory, keyed by the complete serialized parsed GXP program (version, stage/flags, instructions, parameters, literals, interface and sampler metadata) plus a manually bumped translator schema. 64 direct-mapped slots cap growth; exact key comparison handles collisions. Entry size bounded; checksum and SPIR-V structural sanity checks detect corruption; atomic rename on successful write. On failure retranslate; never use imported/guest-writable directories. Checksums are not cryptographic authentication. Bump schema whenever translation or shader ABI changes, and extend key when specialization inputs are added.
- Native ARM64 test in [47808047464](https://github.com/diogoteste45/PitayaNative/actions/runs/47808047464) passes cold miss/warm hit, corruption fallback and distinct shader keys. SDK mode logs hit/miss counts. No benchmark performed.
- Current upload/presentation uses a single command flow and queue-idle wait; changing barriers or removing waits without frame fences would be unsafe. Async staging ring and frame-overlap work remain blocked on resource lifetimes and continuous multi-draw rendering.

## Next measurements on hardware

Record device Vulkan properties and driver, cold/warm shader cache, CPU translation and pipeline creation time, texture upload bytes/time, fence wait, GPU timestamps where supported and frame pacing. Compare same title/scene and render resolution with thermal conditions recorded. The x86_64 emulator is a correctness test, not an Adreno benchmark.

## FSR / FG / driver

No working FSR 1.0 EASU+RCAS compute pipeline, frame generation or custom Turnip loader. First implement an offscreen guest color attachment, storage-image format checks, two compute passes with barriers and verified output, then final presentation. Frame generation requires real frame history and pacing. A custom driver requires correct loader/ICD integration and real device tests; system Vulkan remains the only supported path. Per-game resolution and performance preferences are stored, not a promise of active game rendering.
