# Launcher milestone

Kotlin launcher, SAF VPK or document-tree import into private app storage, bounded extraction with path traversal rejection, game list, worker-thread C++ generation through ARM64 JNI, indeterminate progress, export of launcher logs and a separate GameActivity Vulkan diagnostic.

No on-device C++ compiler or guest execution is integrated. The compile button emits source only and reports this limitation. Import accepts a root eboot.bin but does not decrypt it. Game metadata currently uses the selected filename or a generic dump label. Vulkan logs use Android logcat and are not included in the launcher export yet. Physical installation and SAF interaction still require verification.

## Pitaya interface (0.1.1-dev)

Original dark navy, dragon-fruit pink and leaf-green branding, vector launcher icon, Games/Import/Settings navigation, searchable local library, generated/pending filters, local game icons and bounded PARAM.SFO parsing, per-game detail sheet, and diagnostic settings. The Peanuts Native library/prepare flow inspired navigation, not reused code or assets. The game card status means C++ source exists, not an executable. Vulkan native code is unchanged; the user reported the prior triangle diagnostic rendered on the target device, with no independent log supplied.
