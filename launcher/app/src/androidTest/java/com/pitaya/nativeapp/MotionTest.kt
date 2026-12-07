package com.pitaya.nativeapp

import android.view.View
import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.platform.app.InstrumentationRegistry
import org.junit.Assert.*
import org.junit.Test
import org.junit.runner.RunWith

@RunWith(AndroidJUnit4::class)
class MotionTest {
    @Test fun disabledMotionLeavesViewAtRest(){
        val instrumentation=InstrumentationRegistry.getInstrumentation()
        instrumentation.runOnMainSync {
            val view=View(instrumentation.targetContext)
            val motion=PitayaMotion {false}
            assertFalse(motion.enabled())
            view.alpha=.3f;view.translationX=48f;view.translationY=18f
            motion.enter(view,40f,20f,200)
            assertEquals(1f,view.alpha,0f)
            assertEquals(0f,view.translationX,0f)
            assertEquals(0f,view.translationY,0f)
            view.scaleX=.5f;view.scaleY=.5f;view.rotation=15f
            motion.hero(view)
            assertEquals(1f,view.scaleX,0f)
            assertEquals(1f,view.scaleY,0f)
            assertEquals(0f,view.rotation,0f)
        }
    }
}
