# Testing

GitHub Actions is the sole build and validation path. Desktop CTest exercises synthetic ARM/Thumb leaf lifting and HLE primitives. Android builds the actual ARM64 debug APK. A separate x86_64 emulator job installs an instrumentation build, imports a synthetic ZIP/VPK containing a plaintext ARM ELF, checks the game is listed in a launched MainActivity, and rejects path traversal. This is not a physical Adreno 610 test; it also does not automate the system SAF picker itself.
