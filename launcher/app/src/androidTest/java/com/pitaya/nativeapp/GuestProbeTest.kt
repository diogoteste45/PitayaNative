package com.pitaya.nativeapp
import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.platform.app.InstrumentationRegistry
import org.junit.Assert.*
import org.junit.Test
import org.junit.runner.RunWith
import android.os.Process

@RunWith(AndroidJUnit4::class)
class GuestProbeTest {
 @Test fun numericCheckpointSchemaMatchesFullRegisterSet(){
  val snapshot="status=-5 thread=1 pc=0x81000024 library=0x11223344 nid=0xdeadbeef flags=0x0 "+(0..12).joinToString(" "){"r$it=0x0"}+" sp=0x0 lr=0xffffffff"
  assertTrue(GuestProbeClient.validSnapshot(snapshot))
  assertFalse(GuestProbeClient.validSnapshot(snapshot.replace(" r12=0x0","")))
  assertFalse(GuestProbeClient.validSnapshot(snapshot+" path=private"))
 }
 @Test fun nativeProcessDeathKeepsLauncherAliveAndCheckpoint(){
  val context=InstrumentationRegistry.getInstrumentation().targetContext
  val launcherPid=Process.myPid()
  val result=GuestProbeClient.run(context,true)
  assertEquals(result.report.replace("\n"," | "),"process_died",result.outcome)
  assertTrue(result.report,result.report.contains("nid=0xdeadbeef"))
  assertTrue(result.report,result.report.contains("pc=0x81000024"))
  assertTrue(result.report,result.report.contains("mode=native_sigkill"))
  assertEquals(launcherPid,Process.myPid())
  assertEquals(result.report,GuestProbeClient.lastReport(context))
  val next=GuestProbeClient.run(context,false)
  assertEquals(next.report.replace("\n"," | "),"finished",next.outcome)
  assertTrue(next.report,next.report.contains("status=-5 thread=1"))
 }
}
