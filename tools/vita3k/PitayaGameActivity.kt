package com.pitaya.nativeapp

import android.os.Handler
import android.os.Looper
import android.os.Process
import android.os.SystemClock
import android.graphics.Color
import android.graphics.drawable.GradientDrawable
import android.view.Gravity
import android.view.MotionEvent
import android.widget.LinearLayout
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
    private val pads = mutableListOf<LinearLayout>()
    private lateinit var panel: LinearLayout

    private fun dp(value: Int) = (value * resources.displayMetrics.density).toInt()

    private fun panelToggle(label: String, target: () -> List<android.view.View>): android.widget.Switch =
        android.widget.Switch(this).apply {
            text = label
            setTextColor(Color.WHITE)
            isChecked = target().all { it.visibility == android.view.View.VISIBLE }
            setOnCheckedChangeListener { _, checked ->
                target().forEach { it.visibility = if (checked) android.view.View.VISIBLE else android.view.View.GONE }
            }
        }

    private fun addSidebar() {
        val grip = TextView(this).apply {
            text = "≡"
            contentDescription = "Abrir ajustes do Pitaya"
            textSize = 24f
            setTextColor(Color.WHITE)
            gravity = Gravity.CENTER
            background = GradientDrawable().apply {
                cornerRadius = dp(12).toFloat()
                setColor(0xe63a2036.toInt())
            }
        }
        panel = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setPadding(dp(20), dp(16), dp(20), dp(16))
            background = GradientDrawable().apply {
                cornerRadius = dp(20).toFloat()
                setColor(0xf51d1323.toInt())
                setStroke(dp(1), 0xff74405f.toInt())
            }
            addView(TextView(this@PitayaGameActivity).apply {
                text = "Pitaya • Sessão"
                textSize = 22f
                setTextColor(0xffff75aa.toInt())
            })
            addView(panelToggle("HUD de desempenho") { listOf(hud) })
            addView(panelToggle("Controles de toque") { pads })
            addView(android.widget.Button(this@PitayaGameActivity).apply {
                text = "Diagnóstico de vídeo"
                setOnClickListener { hud.performLongClick() }
            })
            addView(android.widget.Button(this@PitayaGameActivity).apply {
                text = "Voltar ao jogo"
                setOnClickListener { panel.visibility = android.view.View.GONE }
            })
            visibility = android.view.View.GONE
        }
        grip.setOnClickListener {
            panel.visibility = if (panel.visibility == android.view.View.VISIBLE)
                android.view.View.GONE else android.view.View.VISIBLE
        }
        addContentView(panel, FrameLayout.LayoutParams(dp(250), -2, Gravity.END or Gravity.CENTER_VERTICAL)
            .apply { marginEnd = dp(55) })
        addContentView(grip, FrameLayout.LayoutParams(dp(44), dp(44), Gravity.END or Gravity.CENTER_VERTICAL)
            .apply { marginEnd = dp(8) })
    }

    private fun metricLine(fps: Int?, cpu: Long?, gpu: Int?): CharSequence {
        val rows = listOf(
            Triple("GPU ADRENO", gpu?.let { "$it%" } ?: "—", 0xff73d19b.toInt()),
            Triple("CPU APP", cpu?.let { "$it%" } ?: "—", 0xff79b9ef.toInt()),
            Triple("FPS", fps?.toString() ?: "—", Color.WHITE)
        )
        return android.text.SpannableStringBuilder().apply {
            for ((label, value, color) in rows) {
                if (isNotEmpty()) append('\n')
                val start = length
                append(label.padEnd(13))
                setSpan(android.text.style.ForegroundColorSpan(color), start, length, 0)
                append(value)
            }
        }
    }
    private var lastCpu = 0L
    private var lastTime = 0L
    private val cores = Runtime.getRuntime().availableProcessors().coerceAtLeast(1)
    private external fun engineFps(): Int
    private external fun attachController()
    private external fun setButton(button: Int, pressed: Boolean)
    @Volatile private var controlsReady = false

    private fun addPad(rows: List<List<Pair<String, Int>>>, gravity: Int) {
        val pad = LinearLayout(this).apply { orientation = LinearLayout.VERTICAL }
        pads.add(pad)
        val size = dp(43)
        for (buttons in rows) {
            val row = LinearLayout(this).apply { this.gravity = Gravity.CENTER }
            for ((label, code) in buttons) {
                val button = TextView(this).apply {
                    text = label
                    setTextColor(Color.WHITE)
                    this.gravity = Gravity.CENTER
                    setSingleLine(true)
                    textSize = if (label.length > 2) 10f else 19f
                    background = GradientDrawable().apply {
                        cornerRadius = size / 2f
                        orientation = GradientDrawable.Orientation.TL_BR
                        colors = intArrayOf(0xce673650.toInt(), 0xd926182b.toInt())
                        setStroke(dp(1), 0xffcc709c.toInt())
                    }
                    setOnTouchListener { view, event ->
                        when (event.actionMasked) {
                            MotionEvent.ACTION_DOWN -> {
                                if (controlsReady) setButton(code, true)
                                view.alpha = 0.65f
                            }
                            MotionEvent.ACTION_UP, MotionEvent.ACTION_CANCEL -> {
                                if (controlsReady) setButton(code, false)
                                view.alpha = 1f
                            }
                        }
                        true
                    }
                }
                row.addView(button, LinearLayout.LayoutParams(size, size).apply { setMargins(3, 3, 3, 3) })
            }
            pad.addView(row)
        }
        addContentView(pad, FrameLayout.LayoutParams(-2, -2, gravity).apply {
            setMargins(size / 3, size / 3, size / 3, size / 3)
        })
    }

    private fun readGpuUsage(): Int? {
        val root = File("/sys/class/kgsl/kgsl-3d0")
        fun read(name: String): String? = runCatching {
            File(root, name).bufferedReader().use { it.readLine()?.trim() }
        }.getOrNull()
        read("gpu_busy_percentage")?.removeSuffix("%")?.trim()?.toIntOrNull()
            ?.takeIf { it in 0..100 }?.let { return it }
        val counters = read("gpubusy")?.split(Regex("\\s+")) ?: return null
        val busy = counters.getOrNull(0)?.toDoubleOrNull() ?: return null
        val total = counters.getOrNull(1)?.toDoubleOrNull() ?: return null
        return if (total > 0 && busy in 0.0..total) (busy / total * 100).toInt() else null
    }

    override fun onCreate(savedInstanceState: android.os.Bundle?) {
        super.onCreate(savedInstanceState)
        addPad(listOf(listOf("↑" to 11), listOf("←" to 13, "↓" to 12, "→" to 14)),
            Gravity.BOTTOM or Gravity.LEFT)
        addPad(listOf(listOf("△" to 3), listOf("□" to 2, "×" to 0, "○" to 1)),
            Gravity.BOTTOM or Gravity.RIGHT)
        addPad(listOf(listOf("L" to 9)), Gravity.TOP or Gravity.LEFT)
        addPad(listOf(listOf("R" to 10)), Gravity.TOP or Gravity.RIGHT)
        addPad(listOf(listOf("SEL" to 4, "START" to 6)), Gravity.BOTTOM or Gravity.CENTER_HORIZONTAL)
        hud = TextView(this).apply {
            setTextColor(Color.WHITE)
            textSize = 12f
            typeface = android.graphics.Typeface.MONOSPACE
            setPadding(20, 10, 20, 10)
            background = GradientDrawable().apply {
                cornerRadius = 18f
                setColor(0xe6281629.toInt())
            }
            text = metricLine(null, null, null)
            setOnLongClickListener {
                val tail = runCatching {
                    java.io.RandomAccessFile(File(filesDir, "vita-runtime/vita3k.log"), "r").use { log ->
                        val length = minOf(log.length(), 24_576L).toInt()
                        val bytes = ByteArray(length)
                        log.seek(log.length() - length)
                        log.readFully(bytes)
                        String(bytes, Charsets.UTF_8)
                    }
                }.getOrDefault("Log do motor indisponível.")
                android.app.AlertDialog.Builder(this@PitayaGameActivity)
                    .setTitle("Diagnóstico da sessão")
                    .setMessage(tail)
                    .setNeutralButton("Copiar") { _, _ ->
                        getSystemService(android.content.ClipboardManager::class.java)
                            ?.setPrimaryClip(android.content.ClipData.newPlainText("Pitaya", tail))
                    }
                    .setPositiveButton("Fechar", null)
                    .show()
                true
            }
        }
        addContentView(hud, FrameLayout.LayoutParams(-2, -2, Gravity.TOP or Gravity.CENTER_HORIZONTAL)
            .apply { topMargin = dp(8) })
        addSidebar()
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
                val gpu = readGpuUsage()
                val fps = runCatching { engineFps() }.getOrNull()?.takeIf { it > 0 }
                ui.post {
                    if (!isDestroyed)
                        hud.text = metricLine(fps, usage, gpu)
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
    fun setCurrentGameId(titleId: String) {
        attachController()
        controlsReady = true
    }
    fun openPauseMenuFromController() = runOnUiThread { finish() }
    fun clearNativeImeState() = Unit
    @Suppress("UNUSED_PARAMETER")
    fun updateNativeImeState(active: Boolean, dialog: Boolean, text: String,
        cursor: Int, start: Int, end: Int, multiline: Boolean, enterLabel: String) = Unit
    @Suppress("UNUSED_PARAMETER")
    fun setKeyboardActive(active: Boolean) = Unit
}
