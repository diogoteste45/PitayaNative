package com.pitaya.nativeapp
import androidx.test.core.app.ActivityScenario
import androidx.test.ext.junit.runners.AndroidJUnit4
import org.junit.Assert.*
import org.junit.Test
import org.junit.runner.RunWith
import java.io.File
@RunWith(AndroidJUnit4::class)
class EngineTest{
 @Test fun jniEngineLoaded(){ActivityScenario.launch(MainActivity::class.java).use{scenario->scenario.onActivity{a->val log=File(a.filesDir,"pitaya-engine.log").readText();assertTrue(log.contains("engine loaded"));assertTrue(log.contains("AOT fixture executed: r0=42, memory=42, Z=1"));assertTrue(log,log.contains("SCE import fixture executed status=0"));assertTrue(log.contains("unimplemented NID 0xdeadbeef"));if(androidx.test.platform.app.InstrumentationRegistry.getArguments().getString("pitayaSdkGuest")=="true")assertTrue(log,log.contains("SDK homebrew executed status=0 r0=0"))}}}
}
