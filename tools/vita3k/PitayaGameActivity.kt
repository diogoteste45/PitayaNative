package com.pitaya.nativeapp

import android.os.Handler
import android.os.Looper
import android.os.Process
import android.os.SystemClock
import android.graphics.Color
import android.graphics.drawable.GradientDrawable
import android.view.Gravity
import android.widget.FrameLayout
import android.widget.TextView
import java.io.File
import java.util.concurrent.Executors
import org.libsdl.app.SDLActivity

/** Fullscreen rendering surface for an installed game, launched by the Pitaya library. */
class PitayaGameActivity : SDLActivity() {
    private val ui = Handler(Looper.getMainLooper())
    private val sampler = Executors.newSingleThreadExecutor()
    private lateinit var hud: TextView
    private var lastCpu = 0L
    private var lastTime = 0L
    private val cores = Runtime.getRuntime().availableProcessors().coerceAtLeast(1)
    private external fun engineFps(): Int

    override fun onCreate(savedInstanceState: android.os.Bundle?) {
        super.onCreate(savedInstanceState)
        hud = TextView(this).apply {
            setTextColor(Color.WHITE)
            textSize = 13f
            setPadding(20, 10, 20, 10)
            background = GradientDrawable().apply {
                cornerRadius = 18f
                setColor(0xe6281629.toInt())
            }
            text = "FPS —   CPU —   GPU —"
        }
        addContentView(hud, FrameLayout.LayoutParams(-2, -2, Gravity.TOP or Gravity.CENTER_HORIZONTAL)
            .apply { topMargin = 14 })
    }

    private val sample = object : Runnable {
        override fun run() {
            val time = SystemClock.elapsedRealtime()
            val cpu = Process.getElapsedCpuTime()
            val usage = if (lastTime == 0L || time <= lastTime) null
                else ((cpu - lastCpu) * 100 / ((time - lastTime) * cores)).coerceIn(0, 100)
            lastTime = time
            lastCpu = cpu
            sampler.execute {
                val gpu = runCatching {
                    File("/sys/class/kgsl/kgsl-3d0/gpu_busy_percentage").bufferedReader()
                        .use { it.readLine()?.trim()?.removeSuffix("%")?.trim()?.toIntOrNull() }
                }.getOrNull()?.takeIf { it in 0..100 }
                val fps = runCatching { engineFps() }.getOrNull()?.takeIf { it > 0 }
                ui.post {
                    if (!isDestroyed)
                        hud.text = "FPS ${fps ?: "—"}   CPU ${usage?.let { "$it%" } ?: "—"}   GPU ${gpu?.let { "$it%" } ?: "—"}"
                }
            }
            ui.postDelayed(this, 1000L)
        }
    }

    override fun onResume() {
        super.onResume()
        lastTime = 0L
        ui.post(sample)
    }

    override fun onPause() {
        ui.removeCallbacks(sample)
        super.onPause()
    }

    override fun onDestroy() {
        ui.removeCallbacks(sample)
        sampler.shutdownNow()
        super.onDestroy()
    }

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
