# Performance milestone

Per-game JSON profiles are stored separately from imported game data. The Android editor provides a draggable controller-layout preview, a low-end Adreno 610 profile, and resolution preferences. These settings are persisted but not applied to guest execution because the guest runtime and GXM renderer are not ready.

No FSR or frame-generation implementation is claimed. FSR 1.0 needs genuine EASU and RCAS compute passes connected to a working offscreen guest image. Frame generation requires usable frame history, motion estimation, synchronization and pacing. Neither is enabled by placeholder controls.
