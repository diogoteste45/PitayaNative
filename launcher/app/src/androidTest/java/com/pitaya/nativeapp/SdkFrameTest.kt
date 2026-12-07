package com.pitaya.nativeapp
import android.content.Intent
import android.os.SystemClock
import android.view.KeyEvent
import android.view.MotionEvent
import androidx.test.core.app.ActivityScenario
import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.platform.app.InstrumentationRegistry
import org.junit.Assert.*
import org.junit.Assume.assumeTrue
import org.junit.Test
import org.junit.runner.RunWith
import java.io.File

@RunWith(AndroidJUnit4::class)
class SdkFrameTest {
    @Test fun actualGuestFramebufferPresented(){
        assumeTrue(InstrumentationRegistry.getArguments().getString("pitayaSdkGuest")=="true")
        val context=InstrumentationRegistry.getInstrumentation().targetContext
        ActivityScenario.launch(MainActivity::class.java).use { }
        val file=File(context.filesDir,"pitaya-engine.log")
        val offset=file.length().toInt()
        val intent=Intent(context,VulkanActivity::class.java).putExtra("sdkGuest",true)
        ActivityScenario.launch<VulkanActivity>(intent).use {
            val end=SystemClock.elapsedRealtime()+20000L
            var trace=""
            while(SystemClock.elapsedRealtime()<end){
                val bytes=file.readBytes()
                trace=if(bytes.size>=offset)String(bytes,offset,bytes.size-offset,Charsets.UTF_8) else String(bytes,Charsets.UTF_8)
                if(trace.contains("SDK guest framebuffer submitted and presented")||trace.contains("Vulkan error:"))break
                SystemClock.sleep(100)
            }
            assertTrue(trace,trace.contains("SDK homebrew executed status=0 r0=0"))
            assertTrue(trace,trace.contains("call _sceDisplaySetFrameBuf"))
            assertTrue(trace,trace.contains("SDK guest framebuffer submitted and presented via Vulkan"))
        }
    }
    @Test fun actualGxmDrawPresented(){
        assumeTrue(InstrumentationRegistry.getArguments().getString("pitayaSdkGuest")=="true")
        val context=InstrumentationRegistry.getInstrumentation().targetContext
        ActivityScenario.launch(MainActivity::class.java).use { }
        val file=File(context.filesDir,"pitaya-engine.log")
        val offset=file.length().toInt()
        val intent=Intent(context,VulkanActivity::class.java).putExtra("sdkGxm",true)
        ActivityScenario.launch<VulkanActivity>(intent).use {
            val end=SystemClock.elapsedRealtime()+20000L
            var trace=""
            while(SystemClock.elapsedRealtime()<end){
                val bytes=file.readBytes()
                trace=if(bytes.size>=offset)String(bytes,offset,bytes.size-offset,Charsets.UTF_8) else String(bytes,Charsets.UTF_8)
                if(trace.contains("SDK GXM indexed draw submitted and presented")||trace.contains("Vulkan error:"))break
                SystemClock.sleep(100)
            }
            assertTrue(trace,trace.contains("SDK homebrew executed status=0 r0=0"))
            assertTrue(trace,trace.contains("call sceGxmDraw"))
            assertTrue(trace,trace.contains("call sceGxmDisplayQueueAddEntry"))
            assertFalse(trace,trace.contains("call _sceDisplaySetFrameBuf"))
            assertTrue(trace,trace.contains("SDK GXM indexed draw submitted and presented via Vulkan"))
        }
    }
    @Test fun texturedQuadGpuReadback(){
        assumeTrue(InstrumentationRegistry.getArguments().getString("pitayaSdkGuest")=="true")
        val context=InstrumentationRegistry.getInstrumentation().targetContext
        ActivityScenario.launch(MainActivity::class.java).use { }
        val file=File(context.filesDir,"pitaya-engine.log")
        val offset=file.length().toInt()
        val intent=Intent(context,VulkanActivity::class.java).putExtra("sdkTextured",true)
        ActivityScenario.launch<VulkanActivity>(intent).use {
            val end=SystemClock.elapsedRealtime()+20000L
            var trace=""
            while(SystemClock.elapsedRealtime()<end){
                val bytes=file.readBytes()
                trace=if(bytes.size>=offset)String(bytes,offset,bytes.size-offset,Charsets.UTF_8) else String(bytes,Charsets.UTF_8)
                if(trace.contains("SDK GXM textured quad GPU pixels verified")||trace.contains("Vulkan error:"))break
                SystemClock.sleep(100)
            }
            assertTrue(trace,trace.contains("SDK homebrew executed status=0 r0=0"))
            assertTrue(trace,trace.contains("call sceGxmTextureInitLinear"))
            assertTrue(trace,trace.contains("call sceGxmSetFragmentTexture"))
            assertTrue(trace,trace.contains("call sceGxmDraw"))
            assertTrue(trace,trace.contains("call sceGxmDisplayQueueAddEntry"))
            assertFalse(trace,trace.contains("call _sceDisplaySetFrameBuf"))
            assertTrue(trace,trace.contains("SDK GXM textured quad GPU pixels verified"))
        }
    }
    @Test fun cubeDepthGpuReadback(){
        assumeTrue(InstrumentationRegistry.getArguments().getString("pitayaSdkGuest")=="true")
        val context=InstrumentationRegistry.getInstrumentation().targetContext
        ActivityScenario.launch(MainActivity::class.java).use { }
        val file=File(context.filesDir,"pitaya-engine.log")
        val offset=file.length().toInt()
        val intent=Intent(context,VulkanActivity::class.java).putExtra("sdkCube",true)
        ActivityScenario.launch<VulkanActivity>(intent).use {
            val end=SystemClock.elapsedRealtime()+20000L
            var trace=""
            while(SystemClock.elapsedRealtime()<end){
                val bytes=file.readBytes()
                trace=if(bytes.size>=offset)String(bytes,offset,bytes.size-offset,Charsets.UTF_8) else String(bytes,Charsets.UTF_8)
                if(trace.contains("SDK GXM static cube depth pixels verified")||trace.contains("Vulkan error:"))break
                SystemClock.sleep(100)
            }
            assertTrue(trace,trace.contains("SDK homebrew executed status=0 r0=0"))
            assertTrue(trace,trace.contains("call sceGxmDepthStencilSurfaceInit"))
            assertTrue(trace,trace.contains("call sceGxmSetFrontDepthFunc"))
            assertTrue(trace,trace.contains("call sceGxmSetFragmentTexture"))
            assertTrue(trace,trace.contains("call sceGxmDraw"))
            assertTrue(trace,trace.contains("call sceGxmDisplayQueueAddEntry"))
            assertFalse(trace,trace.contains("call _sceDisplaySetFrameBuf"))
            assertTrue(trace,trace.contains("SDK GXM static cube depth pixels verified"))
        }
    }
    @Test fun cubeRotationGpuReadback(){
        assumeTrue(InstrumentationRegistry.getArguments().getString("pitayaSdkGuest")=="true")
        val context=InstrumentationRegistry.getInstrumentation().targetContext
        ActivityScenario.launch(MainActivity::class.java).use { }
        val file=File(context.filesDir,"pitaya-engine.log")
        val offset=file.length().toInt()
        val intent=Intent(context,VulkanActivity::class.java).putExtra("sdkRotation",true)
        ActivityScenario.launch<VulkanActivity>(intent).use {
            val end=SystemClock.elapsedRealtime()+20000L
            var trace=""
            while(SystemClock.elapsedRealtime()<end){
                val bytes=file.readBytes()
                trace=if(bytes.size>=offset)String(bytes,offset,bytes.size-offset,Charsets.UTF_8) else String(bytes,Charsets.UTF_8)
                if(trace.contains("SDK GXM matrix cube two GPU frames verified")||trace.contains("Vulkan error:"))break
                SystemClock.sleep(100)
            }
            assertTrue(trace,trace.contains("SDK homebrew executed status=0 r0=0"))
            assertTrue(trace,trace.contains("call sceGxmDepthStencilSurfaceInit"))
            assertTrue(trace,trace.contains("call sceGxmSetFrontDepthFunc"))
            assertTrue(trace,trace.contains("call sceGxmSetUniformDataF"))
            assertTrue(trace,trace.contains("call sceGxmSetVertexDefaultUniformBuffer"))
            assertTrue(trace,trace.contains("call sceGxmSetFragmentTexture"))
            assertTrue(trace,trace.contains("call sceGxmDraw"))
            assertTrue(trace,trace.contains("call sceGxmDisplayQueueAddEntry"))
            assertFalse(trace,trace.contains("call _sceDisplaySetFrameBuf"))
            assertTrue(trace,trace.contains("SDK GXM matrix cube two GPU frames verified"))
        }
    }
    @Test fun pvrtcGuestUploadGpuReadback(){
        assumeTrue(InstrumentationRegistry.getArguments().getString("pitayaSdkGuest")=="true")
        val context=InstrumentationRegistry.getInstrumentation().targetContext
        ActivityScenario.launch(MainActivity::class.java).use { }
        val file=File(context.filesDir,"pitaya-engine.log")
        for(bpp in listOf(2,4)){
            val offset=file.length().toInt()
            ActivityScenario.launch<VulkanActivity>(Intent(context,VulkanActivity::class.java).putExtra("sdkPvrtc",bpp)).use {
                val end=SystemClock.elapsedRealtime()+20000L
                var trace=""
                val marker="SDK PVRTC${bpp}bpp GXM GPU pixels verified"
                while(SystemClock.elapsedRealtime()<end){
                    val bytes=file.readBytes()
                    trace=if(bytes.size>=offset)String(bytes,offset,bytes.size-offset,Charsets.UTF_8) else String(bytes,Charsets.UTF_8)
                    if(trace.contains(marker)||trace.contains("Vulkan error:"))break
                    SystemClock.sleep(100)
                }
                assertTrue(trace,trace.contains("SDK homebrew executed status=0 r0=0"))
                assertTrue(trace,trace.contains("call sceGxmTextureInitSwizzled"))
                assertTrue(trace,trace.contains("call sceGxmSetFragmentTexture"))
                assertTrue(trace,trace.contains(marker))
            }
        }
    }
    @Test fun guestSineAudioDrain(){
        assumeTrue(InstrumentationRegistry.getArguments().getString("pitayaSdkGuest")=="true")
        val context=InstrumentationRegistry.getInstrumentation().targetContext
        ActivityScenario.launch(MainActivity::class.java).use { }
        val file=File(context.filesDir,"pitaya-engine.log")
        val offset=file.length().toInt()
        ActivityScenario.launch<VulkanActivity>(Intent(context,VulkanActivity::class.java).putExtra("sdkAudio",true)).use {
            val end=SystemClock.elapsedRealtime()+15000L
            var trace=""
            while(SystemClock.elapsedRealtime()<end){
                val bytes=file.readBytes()
                trace=if(bytes.size>=offset)String(bytes,offset,bytes.size-offset,Charsets.UTF_8) else String(bytes,Charsets.UTF_8)
                if(trace.contains("SDK audio diagnostic completed")||trace.contains("Vulkan error:"))break
                SystemClock.sleep(100)
            }
            assertTrue(trace,trace.contains("call sceAudioOutOpenPort"))
            assertTrue(trace,trace.contains("call sceAudioOutOutput"))
            assertTrue(trace,trace.contains("call sceAudioOutReleasePort"))
            assertTrue(trace,trace.contains("SDK AAudio PCM write and drain verified"))
            assertTrue(trace,trace.contains("SDK homebrew executed status=0 r0=0"))
            assertFalse(trace,trace.contains("Vulkan error:"))
        }
    }
    @Test fun fsrFinalFramebufferReference(){
        assumeTrue(InstrumentationRegistry.getArguments().getString("pitayaSdkGuest")=="true")
        val context=InstrumentationRegistry.getInstrumentation().targetContext
        ActivityScenario.launch(MainActivity::class.java).use { }
        val file=File(context.filesDir,"pitaya-engine.log")
        val offset=file.length().toInt()
        ActivityScenario.launch<VulkanActivity>(Intent(context,VulkanActivity::class.java).putExtra("sdkFsr",true)).use {
            val end=SystemClock.elapsedRealtime()+30000L
            var trace=""
            while(SystemClock.elapsedRealtime()<end){
                val bytes=file.readBytes()
                trace=if(bytes.size>=offset)String(bytes,offset,bytes.size-offset,Charsets.UTF_8) else String(bytes,Charsets.UTF_8)
                if(trace.contains("FSR final SceDisplay framebuffer verified and presented")||trace.contains("Vulkan error:"))break
                SystemClock.sleep(100)
            }
            assertTrue(trace,trace.contains("FSR EASU + RCAS compute 2x; reference max error="))
            assertTrue(trace,trace.contains("FSR final SceDisplay framebuffer verified and presented"))
            assertFalse(trace,trace.contains("Vulkan error:"))
        }
    }
    @Test fun fsrGxmOffscreenQuad(){
        assumeTrue(InstrumentationRegistry.getArguments().getString("pitayaSdkGuest")=="true")
        val context=InstrumentationRegistry.getInstrumentation().targetContext
        ActivityScenario.launch(MainActivity::class.java).use { }
        val file=File(context.filesDir,"pitaya-engine.log")
        val offset=file.length().toInt()
        ActivityScenario.launch<VulkanActivity>(Intent(context,VulkanActivity::class.java).putExtra("sdkFsrGxm",true)).use {
            val end=SystemClock.elapsedRealtime()+30000L
            var trace=""
            while(SystemClock.elapsedRealtime()<end){
                val bytes=file.readBytes()
                trace=if(bytes.size>=offset)String(bytes,offset,bytes.size-offset,Charsets.UTF_8) else String(bytes,Charsets.UTF_8)
                if(trace.contains("FSR EASU + RCAS GXM offscreen frame verified and presented")||trace.contains("Vulkan error:"))break
                SystemClock.sleep(100)
            }
            assertTrue(trace,trace.contains("call sceGxmDraw"))
            assertTrue(trace,trace.contains("draw_calls=2"))
            assertTrue(trace,trace.contains("compute_dispatches=2"))
            assertTrue(trace,trace.contains("FSR EASU + RCAS GXM offscreen frame verified and presented"))
            assertFalse(trace,trace.contains("Vulkan error:"))
        }
    }
    @Test fun guestInputColorChanges(){
        assumeTrue(InstrumentationRegistry.getArguments().getString("pitayaSdkGuest")=="true")
        val context=InstrumentationRegistry.getInstrumentation().targetContext
        ActivityScenario.launch(MainActivity::class.java).use { }
        val file=File(context.filesDir,"pitaya-engine.log");val offset=file.length().toInt()
        ActivityScenario.launch<VulkanActivity>(Intent(context,VulkanActivity::class.java).putExtra("sdkInput",true)).use { scenario ->
            var cursor=offset
            fun awaitChannel(c:Int){
                val end=SystemClock.elapsedRealtime()+20000L
                var trace=""
                while(SystemClock.elapsedRealtime()<end){
                    val bytes=file.readBytes();trace=if(bytes.size>=cursor)String(bytes,cursor,bytes.size-cursor,Charsets.UTF_8) else String(bytes,Charsets.UTF_8)
                    if(trace.contains("SDK input frame GPU verified channel=$c")||trace.contains("Vulkan error:")){cursor=bytes.size;break}
                    SystemClock.sleep(100)
                }
                assertTrue(trace,trace.contains("SDK input frame GPU verified channel=$c"))
                assertTrue(trace,trace.contains("call sceCtrlPeekBufferPositive")&&trace.contains("call sceTouchPeek"))
                assertFalse(trace,trace.contains("Vulkan error:"))
            }
            awaitChannel(0)
            scenario.onActivity{it.dispatchKeyEvent(KeyEvent(KeyEvent.ACTION_DOWN,KeyEvent.KEYCODE_BUTTON_A))}
            awaitChannel(1)
            scenario.onActivity{val now=SystemClock.uptimeMillis();val ev=MotionEvent.obtain(now,now,MotionEvent.ACTION_DOWN,100f,100f,0);it.dispatchTouchEvent(ev);ev.recycle()}
            awaitChannel(2)
            scenario.onActivity{val now=SystemClock.uptimeMillis();val ev=MotionEvent.obtain(now,now,MotionEvent.ACTION_UP,100f,100f,0);it.dispatchTouchEvent(ev);ev.recycle()}
            awaitChannel(1)
            scenario.onActivity{it.dispatchKeyEvent(KeyEvent(KeyEvent.ACTION_UP,KeyEvent.KEYCODE_BUTTON_A))}
            awaitChannel(0)
        }
    }
}
