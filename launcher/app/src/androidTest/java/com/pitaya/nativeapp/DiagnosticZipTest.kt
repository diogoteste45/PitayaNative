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
 @Test fun exportHasReports(){
  val data=ByteArrayOutputStream()
  val log="[HLE] unimplemented NID 0xdeadbeef\n[HLE] unimplemented NID 0xdeadbeef\nunsupported at 81000000: vadd\nUSSE word 2 0x1234567890abcdef\n[Vulkan] loader=system GPU=test\n"
  DiagnosticZip.write(data,log,"Android test")
  val entries=linkedMapOf<String,String>()
  ZipInputStream(ByteArrayInputStream(data.toByteArray())).use{z->while(true){val e=z.nextEntry?:break;entries[e.name]=z.readBytes().toString(Charsets.UTF_8);z.closeEntry()}}
  assertEquals(5,entries.size)
  assertEquals(log,entries["engine.log"])
  assertTrue(entries["missing-nids.txt"]!!.contains("2\t0XDEADBEEF"))
  assertTrue(entries["unsupported-instructions.txt"]!!.contains("VADD"))
  assertTrue(entries["unsupported-usse.txt"]!!.contains("0X1234567890ABCDEF"))
  assertTrue(entries["device-vulkan.txt"]!!.contains("GPU=test"))
 }
}
