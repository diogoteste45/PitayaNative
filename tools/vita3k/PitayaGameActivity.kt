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
    private val pads = mutableListOf<android.view.View>()
    private lateinit var panel: LinearLayout

    private fun dp(value: Int) = (value * resources.displayMetrics.density).toInt()

    private fun panelToggle(label: String, target: () -> List<android.view.View>): android.widget.Switch =
        android.widget.Switch(this).apply {
            text = label
            setTextColor(Color.WHITE)
            isChecked = target().all { it.visibility == android.view.View.VISIBLE }
            setOnCheckedChangeListener { _, checked ->
                if (!checked) releaseControls()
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

    private var lastCpu = 0L
    private var lastTime = 0L
    private val cores = Runtime.getRuntime().availableProcessors().coerceAtLeast(1)
    private external fun engineFps(): Int
    private external fun gpuModel(): String
    private external fun takePeakMs(): Int

    private val cpuLabel by lazy {
        val soc = if (android.os.Build.VERSION.SDK_INT >= 31) android.os.Build.SOC_MODEL else ""
        when {
            android.os.Build.MODEL == "25062RN2DL" -> "Snapdragon 685"
            soc.isNotBlank() && !soc.equals("unknown", true) -> soc.take(18)
            else -> android.os.Build.HARDWARE.take(18)
        }
    }
    private var gpuLabel = ""
    private var lastMemoryRead = -10000L
    private var appMb = 0L
    private var ramMb = 0L
    private var lastClocks = -5000L
    private var gpuClock: Long? = null
    private var cpuClock: Long? = null
    private val sampling = java.util.concurrent.atomic.AtomicBoolean(false)
    private external fun attachController()
    private external fun setButton(button: Int, pressed: Boolean)
    private external fun setAxis(axis: Int, value: Short)
    private external fun setSurfaceStatus(present: Boolean)
    @Volatile private var controlsReady = false

    override fun createSDLSurface(context: android.content.Context): org.libsdl.app.SDLSurface =
        object : org.libsdl.app.SDLSurface(context) {
            override fun surfaceCreated(holder: android.view.SurfaceHolder) {
                setSurfaceStatus(true)
                super.surfaceCreated(holder)
                if (android.os.Build.VERSION.SDK_INT >= 30 && intent.getStringExtra("title_id") == "PCSE00640") {
                    runCatching { holder.surface.setFrameRate(60f, android.view.Surface.FRAME_RATE_COMPATIBILITY_DEFAULT) }
                }
            }
            override fun surfaceDestroyed(holder: android.view.SurfaceHolder) {
                setSurfaceStatus(false)
                super.surfaceDestroyed(holder)
            }
        }

    private fun immersive() {
        if (android.os.Build.VERSION.SDK_INT >= 28) {
            window.attributes = window.attributes.apply {
                layoutInDisplayCutoutMode = android.view.WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES
            }
        }
        androidx.core.view.WindowCompat.setDecorFitsSystemWindows(window, false)
        androidx.core.view.WindowCompat.getInsetsController(window, window.decorView).apply {
            systemBarsBehavior = androidx.core.view.WindowInsetsControllerCompat.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE
            hide(androidx.core.view.WindowInsetsCompat.Type.systemBars())
        }
    }

    override fun onWindowFocusChanged(hasFocus: Boolean) {
        super.onWindowFocusChanged(hasFocus)
        if (hasFocus) immersive() else releaseControls()
    }

    private fun releaseControls() {
        if (!controlsReady) return
        for (id in listOf(0,1,2,3,4,6,9,10,11,12,13,14)) setButton(id, false)
        for (id in 0..3) setAxis(id, 0)
        pads.filterIsInstance<Stick>().forEach { it.center() }
    }

    private inner class Stick(val axis: Int) : android.view.View(this@PitayaGameActivity) {
        private val paint = android.graphics.Paint(android.graphics.Paint.ANTI_ALIAS_FLAG)
        private var dx = 0f
        private var dy = 0f
        fun center() {
            dx = 0f
            dy = 0f
            invalidate()
        }
        override fun onDraw(canvas: android.graphics.Canvas) {
            val r = width / 2f
            paint.style = android.graphics.Paint.Style.FILL
            paint.color = 0x781a1425
            canvas.drawCircle(r, r, r - 2, paint)
            paint.style = android.graphics.Paint.Style.STROKE
            paint.strokeWidth = dp(1).toFloat()
            paint.color = 0xaaffb1cf.toInt()
            canvas.drawCircle(r, r, r - 2, paint)
            paint.style = android.graphics.Paint.Style.FILL
            paint.color = 0xc6fff1f6.toInt()
            canvas.drawCircle(r + dx*r*.52f, r + dy*r*.52f, r*.39f, paint)
        }
        override fun onTouchEvent(event: MotionEvent): Boolean {
            if (event.actionMasked == MotionEvent.ACTION_UP || event.actionMasked == MotionEvent.ACTION_CANCEL) {
                center()
            } else {
                val x = event.x - width / 2f
                val y = event.y - height / 2f
                val length = maxOf(width * .32f, kotlin.math.sqrt(x*x + y*y))
                dx = x / length
                dy = y / length
                invalidate()
            }
            if (controlsReady) {
                setAxis(axis, (dx * 32767).toInt().toShort())
                setAxis(axis + 1, (dy * 32767).toInt().toShort())
            }
            return true
        }
    }

    private fun place(view: android.view.View, gravity: Int, x: Int, y: Int, w: Int, h: Int) {
        pads.add(view)
        addContentView(view, FrameLayout.LayoutParams(dp(w), dp(h), gravity).apply {
            if ((gravity and Gravity.HORIZONTAL_GRAVITY_MASK) == Gravity.LEFT) leftMargin = dp(x)
            else rightMargin = dp(x)
            if ((gravity and Gravity.VERTICAL_GRAVITY_MASK) == Gravity.TOP) topMargin = dp(y)
            else bottomMargin = dp(y)
        })
    }

    private fun key(label: String, id: Int, gravity: Int, x: Int, y: Int, w: Int = 43, h: Int = 43) {
        val button = TextView(this).apply {
            text = label
            this.gravity = Gravity.CENTER
            setSingleLine(true)
            textSize = if (label.length > 2) 11f else 20f
            setTextColor(when(id) {
                0 -> 0xff89c7ff.toInt()
                1 -> 0xffff809b.toInt()
                2 -> 0xffffaad9.toInt()
                3 -> 0xff7ff0cc.toInt()
                else -> Color.WHITE
            })
            background = GradientDrawable().apply {
                cornerRadius = dp(if (id in 11..14) 11 else 24).toFloat()
                colors = intArrayOf(0xa93c3344.toInt(), 0xba100f19.toInt())
                setStroke(dp(1), 0x88ffffff.toInt())
            }
            setOnTouchListener { v, event ->
                val pressed = event.actionMasked != MotionEvent.ACTION_UP &&
                    event.actionMasked != MotionEvent.ACTION_CANCEL
                if (event.actionMasked != MotionEvent.ACTION_MOVE && controlsReady) setButton(id, pressed)
                v.scaleX = if (pressed) .87f else 1f
                v.scaleY = v.scaleX
                true
            }
        }
        place(button, gravity, x, y, w, h)
    }

    private fun controls() {
        val left = Gravity.BOTTOM or Gravity.LEFT
        val right = Gravity.BOTTOM or Gravity.RIGHT
        key("↑", 11, left, 64, 112)
        key("↓", 12, left, 64, 26)
        key("←", 13, left, 21, 69)
        key("→", 14, left, 107, 69)
        key("△", 3, right, 64, 112)
        key("×", 0, right, 64, 26)
        key("□", 2, right, 107, 69)
        key("○", 1, right, 21, 69)
        key("L", 9, Gravity.TOP or Gravity.LEFT, 24, 14, 85, 37)
        key("R", 10, Gravity.TOP or Gravity.RIGHT, 24, 14, 85, 37)
        place(Stick(0), left, 158, 15, 93, 93)
        place(Stick(2), right, 158, 15, 93, 93)
        val middle = resources.displayMetrics.widthPixels / resources.displayMetrics.density / 2
        key("SELECT", 4, left, middle.toInt() - 74, 13, 68, 32)
        key("START", 6, right, middle.toInt() - 74, 13, 68, 32)
    }

    private fun number(path: String) = runCatching { File(path).readText().trim().toLong() }.getOrNull()

    private fun metricLine(fps: Int?, cpu: Long?, gpu: Int?): CharSequence {
        if (gpuLabel.isBlank()) {
            gpuLabel = gpuModel().replace("(TM)", "").replace("™", "").trim().take(18)
        }
        val peak = takePeakMs()
        val now = SystemClock.elapsedRealtime()
        if (now - lastClocks >= 3000) {
            gpuClock = (number("/sys/class/kgsl/kgsl-3d0/gpuclk")
                ?: number("/sys/class/kgsl/kgsl-3d0/devfreq/cur_freq"))?.div(1000000)
            cpuClock = (0 until cores).mapNotNull {
                number("/sys/devices/system/cpu/cpu$it/cpufreq/scaling_cur_freq")
            }.maxOrNull()?.div(1000)
            lastClocks = now
        }
        if (now - lastMemoryRead >= 10000) {
            val memory = android.app.ActivityManager.MemoryInfo()
            getSystemService(android.app.ActivityManager::class.java)?.getMemoryInfo(memory)
            ramMb = (memory.totalMem - memory.availMem) / 1048576
            appMb = android.os.Debug.getPss() / 1024
            lastMemoryRead = now
        }
        val width = maxOf(9, gpuLabel.length, cpuLabel.length) + 1
        val green = 0xff63dc8f.toInt()
        val blue = 0xff75baff.toInt()
        val orange = 0xffff9438.toInt()
        val out = android.text.SpannableStringBuilder()
        fun field(value: String, color: Int) {
            val start = out.length
            out.append(value)
            out.setSpan(android.text.style.ForegroundColorSpan(color), start, out.length,
                android.text.Spanned.SPAN_EXCLUSIVE_EXCLUSIVE)
        }
        fun row(label: String, color: Int, value: String) {
            field(label.padEnd(width), color)
            field(value + "\n", orange)
        }
        fun percent(value: Number?) = value?.let { "$it%" } ?: "—"
        fun clock(value: Long?) = value?.let { "$it MHz" } ?: "—"
        row(gpuLabel.ifBlank { "GPU" }, green, percent(gpu).padEnd(6) + clock(gpuClock))
        row("MEM APP", green, "$appMb MB")
        row(cpuLabel, blue, percent(cpu).padEnd(6) + clock(cpuClock))
        row("RAM", blue, "$ramMb MB")
        field("VULKAN".padEnd(width), 0xffffa496.toInt())
        field("${fps ?: "—"} FPS", Color.WHITE)
        if (peak > 0) field("  pico $peak ms", if (peak > 33) orange else Color.WHITE)
        return out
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
        immersive()
        controls()
        hud = TextView(this).apply {
            setTextColor(Color.WHITE)
            textSize = 12f
            typeface = android.graphics.Typeface.MONOSPACE
            setPadding(20, 10, 20, 10)
            background = GradientDrawable().apply {
                cornerRadius = 18f
                setColor(0x8c000000.toInt())
            }
            text = "FPS —"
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
        addContentView(hud, FrameLayout.LayoutParams(-2, -2, Gravity.TOP or Gravity.LEFT)
            .apply { leftMargin = dp(122); topMargin = dp(6) })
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
            ui.postDelayed(this, 1000L)
            if (!hud.isShown || !sampling.compareAndSet(false, true)) return
            sampler.execute {
                try {
                    val gpu = readGpuUsage()
                    val fps = engineFps().takeIf { it > 0 }
                    val metrics = metricLine(fps, usage, gpu)
                    ui.post {
                        if (!isDestroyed && hud.isShown) hud.text = metrics
                    }
                } finally {
                    sampling.set(false)
                }
            }
        }
    }

    override fun onResume() {
        super.onResume()
        lastTime = 0L
        ui.post(sample)
    }

    override fun onPause() {
        ui.removeCallbacks(sample)
        releaseControls()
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
    fun openPauseMenuFromController() = runOnUiThread { panel.visibility = android.view.View.VISIBLE }
    fun clearNativeImeState() = Unit
    @Suppress("UNUSED_PARAMETER")
    fun updateNativeImeState(active: Boolean, dialog: Boolean, text: String,
        cursor: Int, start: Int, end: Int, multiline: Boolean, enterLabel: String) = Unit
    @Suppress("UNUSED_PARAMETER")
    fun setKeyboardActive(active: Boolean) = Unit
}
