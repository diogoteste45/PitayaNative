# Development blockers

| Area | Current limitation |
|---|---|
| CI / hardware | GitHub-hosted runners do not provide the target Adreno 610 with Turnip. Emulator tests cannot establish physical GPU compatibility or FPS. |
| Recompiler | Only a bounded straight-line leaf subset; real games need complete ARM/Thumb semantics, relocations, imports, multi-function discovery, memory and control flow. |
| Input | Plain ELF accepted; SELF containers rejected explicitly. No encryption handling or DRM bypass. |
| Native compilation | JNI emits C++ source only; no Android-hosted compiler/linker or guest execution yet. |
| HLE | Primitive host services and unknown-NID errors exist; Vita ABI, bindings, scheduling and system APIs are missing. |
| Graphics | Diagnostic triangle only; actual GXM, GXP/USSE translation, persistent caches, robust swapchain lifecycle and custom Turnip loading are missing. |
| Launcher | Import/list and C++ generation exist. No game launch, SFO metadata parsing, real compilation percentage or full native log export. Emulator test covers archive import and game list, not physical SAF picker interaction. |
| Extras | Profiles/controls preview save JSON only. Guest input, FSR 1.0, frame generation and applied performance modes require a functioning renderer/runtime. |
| Licensing | Vita3K is reference-only. Project Nativ/Nativ-SP is GPL-2.0-or-later; no upstream implementation copied. Choose a compatible project license before importing GPL code. |

Initial CI failure: setup-android attempted the removed SDK package `tools`; direct SDK-manager discovery/bootstrap replaced that action. GameActivity needed explicit AppCompat/Core dependencies and an AppCompat theme. See current Actions runs for verification.
