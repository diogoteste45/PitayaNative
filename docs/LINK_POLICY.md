# Local module discovery and link policy

The launcher stages the selected game's immediate sce_module directory, preserving a safe basename, sorted ordinal, and discovery source (SAF, repeated SAF document ID, or ordinary folder). No full path or document ID is exported. Shared native discovery hashes complete candidates using SHA-256 and deduplicates identical content before mapping/initialization. Bounds: 32 candidates, 7 distinct modules, 128 MiB candidate bytes and 64 MiB unique file bytes. Same module name with different digest is a reported collision, not proof of identity. Names and hashes remain in user-controlled local diagnostic ZIPs; public CI contains original fixtures only.

## Resolution
Match library NID, symbol NID and function/data kind. Prefer exact requested nonzero version. Preserve existing sole-provider fallback when version information is incomplete. When multiple distinct providers offer the same compatible version, prefer the first valid provider in sorted discovery order, with choice and candidate count logged. Multiple incompatible versions without an exact match and conflicting valid addresses within one provider remain errors. Invalid entries are unavailable and never become executable. Missing function providers are counted separately; fallback HLE/stubs/absent are classified honestly, and strict runtime stops on unsupported calls.

The dynamic Vita load/start order has not yet been intercepted; sorted discovery order is a documented fallback, not a claim of exact Vita loader behavior. All modules are mapped before initialization. Initializers remain dependency ordered; multiple start functions in a dependency cycle remain a blocker. TLS allocation stays per thread.

The public libstdc++ lock-tag objects defer_lock, adopt_lock and try_to_lock are classified as data only for the exact three known NIDs in a non-executable segment. Raw data addresses retain bit zero. Other invalid function exports remain unavailable. MAINEXPORT remains lifecycle/metadata, not a generic callable library.

SceLibcParam::__sce_libcparam is bound to the actual mapped libc parameter pointer from the main executable's validated MAINEXPORT process parameter v5/v6. Absent, invalid, ambiguous or unsupported layouts are not replaced with invented objects.

## Accounting
Inspection follows group mapping order for unique candidates. Strict linker independently validates its actual segment ranges. Partial inspection after an error is labeled. Report candidate ordinals separately from runtime module indexes, partial binding counts separately from execution, and the main-image coverage denominator separately from aggregate linked-group statistics.

## ScePerf and initializer evidence
The exact ScePerf capture pointer variable receives shared 32-bit guest storage pointing to a writable zero-initialized 32-bit flag; no host address. Only an exact data NID match uses this fallback. The audit records each resolved target and per-module import categories even on group rejection. Main-only CFG and GXP statistics remain comparable across link outcomes. Module_start order, elapsed time, return status, and skipped starts are logged separately from link status; arbitrary init arrays are not claimed. Runtime byte reach is a distinct decoded-main-image metric.

## Lifecycle entry selection
The exact MAINEXPORT module_start NID 0x935CD196, when present as a uniquely validated executable function, determines the entry address and ARM/Thumb mode. The module-info header RVA is the fallback. Both are logged. Conflicting or invalid explicit lifecycle exports are rejected; no guessed entrypoints or execution of data regions. This selection is distinct from ordinary library provider ordering.

## Explicit alternate plaintext executable selection
The launcher may stage an explicitly user-selected relative BIN/ELF/SELF path from the same imported folder or SAF tree. Default remains eboot.bin. The source files are never replaced or edited, no automatic alternate selection is performed, native ELF/SELF validation and encrypted-segment rejection are unchanged, and AOT fingerprint checking still applies to the selected file. Selection is stored separately, invalidates stale analysis, and can be reset. Dynamic module loading remains unsupported; this feature does not implement any third-party loader or protection workaround.

### Module request diagnostics
An unresolved user-mode sceKernelLoadStartModule call may report its six arguments and confined app-relative file metadata. The probe reads only bounded header and segment table metadata, classifies unknown fields conservatively, never maps or executes payload, and does not classify the NID as implemented. It does not modify guest return/status output or auto-select another executable. Public CI uses synthetic headers only. No full host path or file contents in the diagnostic.

### Incremental link planning
Prepare a detached candidate before any activation. The plan retains established function targets, validates newly resolved function aliases, applies candidate-only data relocations, and computes bounded TLS offsets. A plan is not a loaded module; it has no guest UID or successful start result. Reject out-of-arena and overlapping segments, ambiguous providers and cyclic aliases. Live memory and existing data relocations must remain unchanged until a separate synchronized activation transaction is implemented. Existing private-input rules remain unchanged.

Host-controlled activation is limited to quiescent ordinary TLS-free modules in dedicated allocations. It requires explicit valid stop export, uses actual lifecycle calls, removes only the last added module, and retains the arena rather than recycling it. A nonzero or faulting lifecycle result blocks further execution. The caller must guarantee that no guest-held references survive teardown; this is not a general guest unload ABI. Reference: VitaSDK public module manager ABI and module lifecycle export NIDs (https://docs.vitasdk.org/group__SceModulemgrUser.html). No third-party implementation copied.
