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
 @Test fun exportHasReports(){
  val data=ByteArrayOutputStream()
  val log="[HLE] unimplemented NID 0xdeadbeef\n[HLE] unimplemented NID 0xdeadbeef\nunsupported at 81000000: vadd\nUSSE word 2 0x1234567890abcdef\n[Vulkan] loader=system GPU=test\n"
  DiagnosticZip.write(data,log,"Android test","test-version","0123456789012345678901234567890123456789","module.so\t0\t1\n","sequence\tthread\tlibrary NID\tfunction NID\n1\t1\t0x1\t0x2\n")
  val entries=linkedMapOf<String,String>()
  ZipInputStream(ByteArrayInputStream(data.toByteArray())).use{z->while(true){val e=z.nextEntry?:break;entries[e.name]=z.readBytes().toString(Charsets.UTF_8);z.closeEntry()}}
  assertEquals(10,entries.size)
  assertTrue(entries["compatibility.txt"]!!.contains("Nenhum relatório"))
  assertTrue(entries["engine-version.txt"]!!.contains("commit=0123456789012345678901234567890123456789"))
  assertTrue(entries["loaded-modules.txt"]!!.contains("module.so\t0\t1"))
  assertTrue(entries["last-200-hle.txt"]!!.contains("1\t1\t0x1\t0x2"))
  assertEquals(log,entries["engine.log"])
  assertTrue(entries["missing-nids.txt"]!!.contains("2\t0XDEADBEEF"))
  assertTrue(entries["unsupported-instructions.txt"]!!.contains("VADD"))
  assertTrue(entries["unsupported-usse.txt"]!!.contains("0X1234567890ABCDEF"))
  assertTrue(entries["device-vulkan.txt"]!!.contains("GPU=test"))
 }
}
