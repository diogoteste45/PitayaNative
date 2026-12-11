package org.vita3k.emulator

import android.os.Build
import org.vita3k.emulator.data.InstallCallback

// Package and signatures match the pinned engine's JNI exports.
internal object NativeLib {
    val available: Boolean by lazy {
        if (Build.VERSION.SDK_INT < 28) return@lazy false
        try {
            System.loadLibrary("Vita3K")
            true
        } catch (_: UnsatisfiedLinkError) {
            false
        }
    }

    external fun prepareFrontend(): Boolean
    external fun init(storagePath: String): Boolean
    external fun setPitayaUpscaling(enable: Boolean): Boolean
    external fun getFirmwareInstallStateMask(): Int
    external fun isInitialized(): Boolean
    external fun installArchive(path: String, callback: InstallCallback, forceReinstall: Boolean): Boolean
    external fun installFirmware(path: String, callback: InstallCallback): String
}
