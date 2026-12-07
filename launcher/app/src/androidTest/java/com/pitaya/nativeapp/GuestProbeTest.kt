package com.pitaya.nativeapp
import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.platform.app.InstrumentationRegistry
import org.junit.Assert.*
import org.junit.Test
import org.junit.runner.RunWith
import android.os.Process

@RunWith(AndroidJUnit4::class)
class GuestProbeTest {
 @Test fun nativeProcessDeathKeepsLauncherAliveAndCheckpoint(){
  val context=InstrumentationRegistry.getInstrumentation().targetContext
  val launcherPid=Process.myPid()
  val result=GuestProbeClient.run(context,true)
  assertEquals(result.report,"process_died",result.outcome)
  assertTrue(result.report,result.report.contains("nid=0xdeadbeef"))
  assertTrue(result.report,result.report.contains("pc=0x81000024"))
  assertTrue(result.report,result.report.contains("mode=native_sigkill"))
  assertEquals(launcherPid,Process.myPid())
  assertEquals(result.report,GuestProbeClient.lastReport(context))
  val next=GuestProbeClient.run(context,false)
  assertEquals(next.report,"finished",next.outcome)
  assertTrue(next.report,next.report.contains("status=-5 thread=1"))
 }
}
