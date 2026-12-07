package com.pitaya.nativeapp
import androidx.test.ext.junit.runners.AndroidJUnit4
import org.junit.Assert.*
import org.junit.Test
import org.junit.runner.RunWith
import java.io.ByteArrayInputStream
import java.io.ByteArrayOutputStream
import java.util.zip.ZipInputStream
@RunWith(AndroidJUnit4::class)
class DiagnosticZipTest {
 @Test fun nativeSnapshotRecordsActualFixture(){
  androidx.test.core.app.ActivityScenario.launch(MainActivity::class.java).use{scenario->scenario.onActivity{activity->
   assertTrue(activity.nativeDiagnostics(0),activity.nativeDiagnostics(0).contains("libpitaya_guest_fixture.so"))
   assertTrue(activity.nativeDiagnostics(0),activity.nativeDiagnostics(0).contains("libpitaya_guest_import.so"))
   val calls=activity.nativeDiagnostics(1).trimEnd().lines();assertTrue(calls.size in 2..201)
   assertTrue(activity.nativeDiagnostics(1).contains("0xdeadbeef"))
   assertTrue(BuildConfig.ENGINE_COMMIT.matches(Regex("[0-9a-fA-F]{40}"))||BuildConfig.ENGINE_COMMIT=="unknown")
  }}
 }
 @Test fun nativeCompatibilityReportDoesNotExposeInputName(){
  val context=androidx.test.platform.app.InstrumentationRegistry.getInstrumentation().targetContext
  val fixture=java.io.File(context.filesDir,"private-sentinel.elf")
  val b=java.nio.ByteBuffer.allocate(128).order(java.nio.ByteOrder.LITTLE_ENDIAN)
  b.putInt(0,0x464c457f);b.put(4,1.toByte());b.put(5,1.toByte());b.put(6,1.toByte())
  b.putShort(16,2.toShort());b.putShort(18,40.toShort());b.putInt(20,1);b.putInt(24,0x1000);b.putInt(28,52);b.putShort(40,52.toShort());b.putShort(42,32.toShort());b.putShort(44,1.toShort())
  b.putInt(52,1);b.putInt(56,96);b.putInt(60,0x1000);b.putInt(68,8);b.putInt(72,8);b.putInt(76,5)
  b.putInt(96,0xe3a0002a.toInt());b.putInt(100,0xe12fff1e.toInt());fixture.writeBytes(b.array())
  try{
    androidx.test.core.app.ActivityScenario.launch(MainActivity::class.java).use{scenario->scenario.onActivity{activity->
      activity.nativeCompile(fixture.absolutePath,context.filesDir.absolutePath)
      val report=activity.nativeDiagnostics(2)
      assertTrue(report,report.contains("decoded_instructions=2"))
      assertTrue(report,report.contains("lifted_instructions=2"))
      assertFalse(report,report.contains("private-sentinel"))
      assertFalse(report,report.contains("e3a0002a"))
      val data=ByteArrayOutputStream()
      DiagnosticZip.write(data,"","test","test","unknown","","",report,activity.nativeDiagnostics(3))
      val entries=linkedMapOf<String,String>();ZipInputStream(ByteArrayInputStream(data.toByteArray())).use{z->while(true){val e=z.nextEntry?:break;entries[e.name]=z.readBytes().toString(Charsets.UTF_8);z.closeEntry()}}
      assertEquals(report,entries["compatibility.txt"])
    }}
  }finally{fixture.delete()}
 }
 @Test fun watchdogGuestStopsInAndroid(){
  androidx.test.core.app.ActivityScenario.launch(MainActivity::class.java).use{scenario->scenario.onActivity{activity->
   val start=android.os.SystemClock.elapsedRealtime()
   assertTrue(activity.nativeWatchdogProbe())
   assertTrue(android.os.SystemClock.elapsedRealtime()-start<5000)
   val fault=activity.nativeDiagnostics(3)
   assertTrue(fault,fault.contains("status=-5 thread=1 pc=0x81000024"))
   assertTrue(fault,fault.contains("nid=0xdeadbeef"))
   assertTrue(fault,fault.contains("library=0x11223344"))
  }}
 }
 @Test fun exportHasReports(){
  val data=ByteArrayOutputStream()
  val log="[HLE] unimplemented NID 0xdeadbeef\n[HLE] unimplemented NID 0xdeadbeef\nunsupported at 81000000: vadd\nUSSE word 2 0x1234567890abcdef\n[Vulkan] loader=system GPU=test\n"
  DiagnosticZip.write(data,log,"Android test","test-version","0123456789012345678901234567890123456789","module.so\t0\t1\n","sequence\tthread\tlibrary NID\tfunction NID\n1\t1\t0x1\t0x2\n")
  val entries=linkedMapOf<String,String>()
  ZipInputStream(ByteArrayInputStream(data.toByteArray())).use{z->while(true){val e=z.nextEntry?:break;entries[e.name]=z.readBytes().toString(Charsets.UTF_8);z.closeEntry()}}
  assertEquals(12,entries.size)
  assertTrue(entries["isolated-probe.txt"]!!.contains("Nenhum teste"))
  assertTrue(entries["guest-faults.txt"]!!.contains("Nenhuma falha"))
  assertTrue(entries["compatibility.txt"]!!.contains("Nenhum relatório"))
  assertTrue(entries["engine-version.txt"]!!.contains("commit=0123456789012345678901234567890123456789"))
  assertTrue(entries["loaded-modules.txt"]!!.contains("module.so\t0\t1"))
  assertTrue(entries["last-200-hle.txt"]!!.contains("1\t1\t0x1\t0x2"))
  assertFalse(entries["engine.log"]!!.contains("1234567890abcdef"))
  assertTrue(entries["missing-nids.txt"]!!.contains("2\t0XDEADBEEF"))
  assertTrue(entries["unsupported-instructions.txt"]!!.contains("VADD"))
  assertTrue(entries["unsupported-usse.txt"]!!.contains("1\t2"))
  assertTrue(entries["device-vulkan.txt"]!!.contains("GPU=test"))
 }
}
