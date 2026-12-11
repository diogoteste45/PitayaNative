package com.pitaya.nativeapp

import org.libsdl.app.SDLActivity

/** Fullscreen rendering surface for an installed game, launched by the Pitaya library. */
class PitayaGameActivity : SDLActivity() {
    override fun getLibraries(): Array<String> = arrayOf("Vita3K")

    override fun getArguments(): Array<String> =
        arrayOf("-r", requireNotNull(intent.getStringExtra("title_id")))

    @Suppress("DEPRECATION")
    fun getNativeDisplayRotation(): Int = windowManager.defaultDisplay.rotation

    // JNI callbacks used by the engine's Android session.
    @Suppress("UNUSED_PARAMETER")
    fun setCurrentGameId(titleId: String) = Unit
    fun openPauseMenuFromController() = runOnUiThread { finish() }
    fun clearNativeImeState() = Unit
    @Suppress("UNUSED_PARAMETER")
    fun updateNativeImeState(active: Boolean, dialog: Boolean, text: String,
        cursor: Int, start: Int, end: Int, multiline: Boolean, enterLabel: String) = Unit
    @Suppress("UNUSED_PARAMETER")
    fun setKeyboardActive(active: Boolean) = Unit
}
