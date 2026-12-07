# Game build and execution boundary

GitHub Actions now recompiles an original synthetic ARM ELF into C++, builds a shared library with the Android NDK, packages it and invokes its entry point using dlopen/dlsym. The desktop and Android test check the expected arithmetic, flags and memory. The Android library is a trusted fixture bundled by CI, not a commercial game.

The launcher Prepare action still only produces C++ locally. A full Android-hosted C++ compiler/linker, game-specific builds, ELF/SCE import linking, memory layout, entry ABI and game loop are not implemented. There is no Play button that pretends to launch unsupported games. Do not upload private game dumps to this public repository or Actions. A future private build pipeline must be explicit opt-in, use a private repository and private artifacts, and authenticate returned libraries; it is not configured by this commit.

## v0.1.5 update

The earlier limitations above are partly superseded: the SDK workflow builds a real original VitaSDK SELF and recompiles its ARM code, resolves its tested function NIDs, maps the guest image and stack, packages the trusted generated library, and invokes it via the engine. Android x86_64 presentation passed in run 47789611156. The SDK-specific Developer menu launches this bundled diagnostic only. Arbitrary game execution, guest threads, TLS, GXM and on-device compilation remain unsupported. See PRIVATE_BUILD.md for private workflow templates, not deployed or validated with commercial data.
