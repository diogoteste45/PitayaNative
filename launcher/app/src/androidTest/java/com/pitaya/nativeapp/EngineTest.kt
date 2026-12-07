package com.pitaya.nativeapp
import androidx.test.core.app.ActivityScenario
import androidx.test.ext.junit.runners.AndroidJUnit4
import org.junit.Assert.*
import org.junit.Test
import org.junit.runner.RunWith
import java.io.File
@RunWith(AndroidJUnit4::class)
class EngineTest{
 @Test fun jniEngineLoaded(){ActivityScenario.launch(MainActivity::class.java).use{scenario->scenario.onActivity{a->assertTrue(File(a.filesDir,"pitaya-engine.log").readText().contains("engine loaded"))}}}
}
