package com.pitaya.nativeapp

import android.content.pm.PackageManager
import android.os.SystemClock
import androidx.test.core.app.ActivityScenario
import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.platform.app.InstrumentationRegistry
import org.junit.Assert.*
import org.junit.Assume.assumeTrue
import org.junit.Test
import org.junit.runner.RunWith
import java.io.File

@RunWith(AndroidJUnit4::class)
class GraphicsTest {
    @Test fun textureDiagnosticPresents() {
        val context=InstrumentationRegistry.getInstrumentation().targetContext
        assumeTrue("runner does not advertise Vulkan",context.packageManager.hasSystemFeature(PackageManager.FEATURE_VULKAN_HARDWARE_VERSION))
        val file=File(context.filesDir,"pitaya-engine.log")
        ActivityScenario.launch(MainActivity::class.java).use { }
        val offset=file.length()
        ActivityScenario.launch(VulkanActivity::class.java).use {
            val end=SystemClock.elapsedRealtime()+15000L
            var result=""
            while(SystemClock.elapsedRealtime()<end){
                val bytes=file.readBytes()
                result=if(bytes.size.toLong()>=offset)String(bytes,offset.toInt(),bytes.size-offset.toInt(),Charsets.UTF_8) else String(bytes,Charsets.UTF_8)
                if(result.contains("Vulkan textured triangle submitted and presented")||result.contains("Vulkan error:"))break
                SystemClock.sleep(150)
            }
            assertTrue("Vulkan diagnostic output: $result",result.contains("Vulkan textured triangle submitted and presented"))
        }
    }
}
