package com.pitaya.nativeapp

import android.view.View
import androidx.test.core.app.ActivityScenario
import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.platform.app.InstrumentationRegistry
import org.junit.Assert.*
import org.junit.Test
import org.junit.runner.RunWith
import java.io.ByteArrayInputStream
import java.io.ByteArrayOutputStream
import java.util.zip.ZipEntry
import java.util.zip.ZipOutputStream
import java.nio.ByteBuffer
import java.nio.ByteOrder

@RunWith(AndroidJUnit4::class)
class ImportTest {
    private fun fixture():ByteArray {
        val b=ByteBuffer.allocate(128).order(ByteOrder.LITTLE_ENDIAN)
        b.putInt(0,0x464c457f)
        b.put(4,1.toByte());b.put(5,1.toByte());b.put(6,1.toByte())
        b.putShort(16,2.toShort());b.putShort(18,40.toShort());b.putInt(20,1)
        b.putInt(24,0x1000);b.putInt(28,52);b.putShort(40,52.toShort());b.putShort(42,32.toShort());b.putShort(44,1.toShort())
        b.putInt(52,1);b.putInt(56,96);b.putInt(60,0x1000);b.putInt(68,8);b.putInt(72,8);b.putInt(76,5)
        b.putInt(96,0xe3a0002a.toInt());b.putInt(100,0xe12fff1e.toInt())
        return b.array()
    }
    private fun zip(name:String):ByteArray {
        val out=ByteArrayOutputStream()
        ZipOutputStream(out).use {it.putNextEntry(ZipEntry(name));it.write(fixture());it.closeEntry()}
        return out.toByteArray()
    }
    @Test fun importAndShowGame() {
        val context=InstrumentationRegistry.getInstrumentation().targetContext
        val store=GameStore(context)
        val game=store.importVpk(ByteArrayInputStream(zip("eboot.bin")),"Synthetic Vita test")
        try {
            assertTrue(game.folder.resolve("eboot.bin").isFile)
            assertTrue(store.list().any {it.folder==game.folder})
            ActivityScenario.launch(MainActivity::class.java).use { scenario ->
                scenario.onActivity {activity ->
                    val views=ArrayList<View>()
                    activity.window.decorView.findViewsWithText(views,"Synthetic Vita test",View.FIND_VIEWS_WITH_TEXT)
                    assertTrue("imported title is visible",views.isNotEmpty())
                }
            }
        } finally {game.folder.deleteRecursively()}
    }
    @Test fun rejectTraversal() {
        val context=InstrumentationRegistry.getInstrumentation().targetContext
        val store=GameStore(context)
        try {store.importVpk(ByteArrayInputStream(zip("../escape")),"bad");fail("unsafe archive accepted")}
        catch(expected:IllegalArgumentException) { }
        catch(expected:java.util.zip.ZipException) { }
    }
}
