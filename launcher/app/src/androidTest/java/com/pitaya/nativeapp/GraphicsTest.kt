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
    @Test fun invalidCustomDriverFallsBackToSystem() {
        val context=InstrumentationRegistry.getInstrumentation().targetContext
        assumeTrue(context.packageManager.hasSystemFeature(PackageManager.FEATURE_VULKAN_HARDWARE_VERSION))
        ActivityScenario.launch(MainActivity::class.java).use { }
        val file=File(context.filesDir,"pitaya-engine.log")
        File(context.filesDir,"invalid-driver.so").writeBytes(ByteArray(64))
        val offset=file.length().toInt()
        try{
            ActivityScenario.launch<VulkanActivity>(android.content.Intent(context,VulkanActivity::class.java).putExtra("invalidDriverTest",true)).use{
                val end=SystemClock.elapsedRealtime()+15000L;var trace=""
                while(SystemClock.elapsedRealtime()<end){
                    val bytes=file.readBytes();trace=if(bytes.size>=offset)String(bytes,offset,bytes.size-offset,Charsets.UTF_8) else String(bytes,Charsets.UTF_8)
                    if(trace.contains("Vulkan textured triangle submitted and presented")||trace.contains("Vulkan error:"))break
                    SystemClock.sleep(100)
                }
                assertTrue(trace,trace.contains("[Vulkan] loader=system GPU="))
                assertTrue(trace,trace.contains("fallback=custom driver rejected:"))
                assertTrue(trace,trace.contains("Vulkan textured triangle submitted and presented"))
                assertFalse(trace,trace.contains("Vulkan error:"))
            }
        }finally{File(context.filesDir,"invalid-driver.so").delete()}
    }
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
            assertTrue(result,result.contains("[PERF] frame=1 draw_calls=1 uploads=1 upload_bytes=16 barrier_calls=2 compute_dispatches=0"))
        }
    }
}
