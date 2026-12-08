package com.pitaya.nativeapp

import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.core.app.ActivityScenario
import org.junit.Assert.*
import org.junit.Test
import org.junit.runner.RunWith
import java.io.ByteArrayOutputStream
import java.util.zip.ZipInputStream

@RunWith(AndroidJUnit4::class)
class VulkanDiagnosticExportTest {
 @Test fun exportWithoutRendererRunsSystemProbeAndDoesNotInventCounters(){
  ActivityScenario.launch(MainActivity::class.java).use{scenario->scenario.onActivity{activity->
   val probe=activity.nativeVulkanProbe()
   assertTrue(probe,probe.contains("[Vulkan] loader=system probe=surface_free GPU="))
   assertTrue(probe,probe.contains("probe_extensions")&&probe.contains("VK_KHR_swapchain="))
   assertTrue(probe,probe.contains("render_test=offscreen_triangle_pass"))
   val actual=activity.nativeDiagnostics(4)
   assertTrue(actual,actual.contains("probe=offscreen_triangle")&&actual.contains("pixel_check=pass")&&actual.contains("draw_calls=1")&&actual.contains("barrier_calls=2"))
   fun zip(last:String):Map<String,String>{
    val bytes=ByteArrayOutputStream()
    DiagnosticZip.write(bytes,"","synthetic device","test","test","","",vulkanProbe=probe,lastPerformance=last)
    return ZipInputStream(bytes.toByteArray().inputStream()).use{input->
     buildMap{while(true){val entry=input.nextEntry?:break;put(entry.name,input.readBytes().toString(Charsets.UTF_8));input.closeEntry()}}
    }
   }
   val before=zip("")
   assertTrue(before.getValue("device-vulkan.txt").contains("probe_extensions"))
   assertTrue(before.getValue("performance.txt").contains("render_test=not_measured"))
   val measured="[PERF] frame=1 frame_cpu_us=100 draw_calls=1 uploads=1 barrier_calls=3"
   assertEquals(measured,zip(measured).getValue("performance.txt"))
  }}
 }
}
