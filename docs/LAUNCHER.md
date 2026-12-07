# Launcher milestone

Kotlin launcher, SAF VPK or document-tree import into private app storage, bounded extraction with path traversal rejection, game list, worker-thread C++ generation through ARM64 JNI, indeterminate progress, export of launcher logs and a separate GameActivity Vulkan diagnostic.

No on-device C++ compiler or guest execution is integrated. The compile button emits source only and reports this limitation. Import accepts a root eboot.bin but does not decrypt it. Game metadata currently uses the selected filename or a generic dump label. Vulkan logs use Android logcat and are not included in the launcher export yet. Physical installation and SAF interaction still require verification.

## Pitaya interface (0.1.1-dev)

Original dark navy, dragon-fruit pink and leaf-green branding, vector launcher icon, Games/Import/Settings navigation, searchable local library, generated/pending filters, local game icons and bounded PARAM.SFO parsing, per-game detail sheet, and diagnostic settings. The Peanuts Native library/prepare flow inspired navigation, not reused code or assets. The game card status means C++ source exists, not an executable. Vulkan native code is unchanged; the user reported the prior triangle diagnostic rendered on the target device, with no independent log supplied.

## 0.1.2 — reference-driven launcher

The supplied Peanuts screenshots guide the layout, not copied source/assets. The home screen has a header, help/settings shortcuts and a sparse empty library. A patterned background uses the Pitaya vector; first-run setup has a welcome screen and four steps. Existing game libraries skip first-run setup. Settings use a scrollable left drawer with ten sections. The storage-access step uses Android SAF rather than all-files permission; no Switch keys/firmware workflow is copied. A saved library folder grants persistent read access and scans for a root dump, direct child VPKs and direct child dump folders. Successful source imports are remembered to avoid duplicate imports from the same URI; this is not recursive discovery of arbitrary nested collections or update/DLC management. Original files are not deleted. Unimplemented runtime features appear as explanatory text, not functioning switches. Native Vulkan code is unchanged.

## 0.1.3 — motion

Short Android property animations: sliding settings drawer with independent scrim fade, page fades and vertical motion, directional setup steps with progress segments and animated fruit logo, limited staggered game cards, press feedback and ripples. A persistent option in Aplicativo disables custom motion; system animator disabling is respected. No continuous animation loop, game rendering changes, or extra animation dependencies. Device frame pacing has not been measured.
