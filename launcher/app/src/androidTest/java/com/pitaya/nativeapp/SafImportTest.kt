package com.pitaya.nativeapp
import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.platform.app.InstrumentationRegistry
import androidx.test.core.app.ActivityScenario
import android.provider.DocumentsContract
import org.junit.Assert.*
import org.junit.Test
import org.junit.runner.RunWith
import java.io.File
import java.nio.ByteBuffer
import java.nio.ByteOrder

@RunWith(AndroidJUnit4::class)
class SafImportTest{
 @Test fun fullFolderStaysInProviderAndHleReadsBothAliases(){
  val context=InstrumentationRegistry.getInstrumentation().targetContext
  val root=File(context.filesDir,"synthetic-tree").apply{deleteRecursively();mkdirs()}
  for(name in listOf("Data","sce_module","sce_sys","sce_pfs"))File(root,name).mkdirs()
  File(root,"Data/Texture.bin").writeText("original fixture")
  val b=ByteBuffer.allocate(128).order(ByteOrder.LITTLE_ENDIAN)
  b.putInt(0,0x464c457f);b.put(4,1.toByte());b.put(5,1.toByte());b.put(6,1.toByte())
  b.putShort(16,2.toShort());b.putShort(18,40.toShort());b.putInt(20,1);b.putInt(24,0x1000);b.putInt(28,52);b.putShort(40,52.toShort());b.putShort(42,32.toShort());b.putShort(44,1.toShort())
  b.putInt(52,1);b.putInt(56,96);b.putInt(60,0x1000);b.putInt(68,8);b.putInt(72,8);b.putInt(76,5);b.putInt(96,0xe3a0002a.toInt());b.putInt(100,0xe12fff1e.toInt())
  File(root,"eboot.bin").writeBytes(b.array())
  File(root,"backup").mkdirs();val alternate=b.array().clone().also{it[96]=0x2b};File(root,"backup/other.bin").writeBytes(alternate)
  File(root,"sce_module/sample.suprx").writeBytes(b.array())
  val s=ByteBuffer.allocate(128).order(ByteOrder.LITTLE_ENDIAN)
  s.putInt(0,0x46535000);s.putInt(8,52);s.putInt(12,72);s.putInt(16,2)
  s.putShort(20,0.toShort());s.putShort(22,0x0204.toShort());s.putInt(24,7);s.putInt(28,8);s.putInt(32,0)
  s.putShort(36,6.toShort());s.putShort(38,0x0204.toShort());s.putInt(40,10);s.putInt(44,12);s.putInt(48,8)
  s.position(52);s.put("TITLE\u0000TITLE_ID\u0000".toByteArray());s.position(72);s.put("Pitaya\u0000".toByteArray());s.position(80);s.put("TEST00001\u0000".toByteArray())
  File(root,"sce_sys/param.sfo").writeBytes(s.array())
  val image=android.graphics.Bitmap.createBitmap(32,32,android.graphics.Bitmap.Config.ARGB_8888)
  image.eraseColor(android.graphics.Color.MAGENTA)
  File(root,"sce_sys/ICON0.PNG").outputStream().use{assertTrue(image.compress(android.graphics.Bitmap.CompressFormat.PNG,100,it))}
  image.recycle()
  val tree=DocumentsContract.buildTreeDocumentUri("com.pitaya.nativeapp.synthetic-tree","root")
  val store=GameStore(context)
  val game=store.importTreeAt(tree,"root","fallback")
  try{
    assertEquals("Pitaya",game.title);assertEquals("TEST00001",game.metadata["TITLE_ID"])
    val icon=store.icon(game)
    assertNotNull(icon);assertEquals(android.graphics.Color.MAGENTA,icon!!.getPixel(0,0));icon.recycle()
    assertTrue(store.knownHeader(File(root,"eboot.bin").inputStream()))
    assertEquals(game.folder,store.importTreeAt(tree,"root","fallback").folder)
    assertEquals(tree,GameStore(context).list().single{it.folder==game.folder}.tree)
    assertFalse(File(game.folder,"Data").exists());assertFalse(File(game.folder,"eboot.bin").exists())
    store.selectExecutable(game,"backup/other.bin")
    store.withAnalysisInput(game){input,_,_->assertArrayEquals(alternate,input.readBytes())}
    assertArrayEquals(b.array(),File(root,"eboot.bin").readBytes())
    store.selectExecutable(game,"eboot.bin")
    val access=SafGameAccess(context,tree,"root")
    assertEquals("original fixture",access.open("data/TEXTURE.BIN").bufferedReader().use{it.readText()})
    assertTrue(access.hasPfs())
    assertEquals("root",access.locateGameRoot())
    ActivityScenario.launch(MainActivity::class.java).use{scenario->scenario.onActivity{activity->
      assertTrue(activity.nativeSafMountProbe(access,"TEST00001",store.saveRoot(game).absolutePath,"data/TEXTURE.BIN"))
      val emptyModules=File(game.folder,"synthetic-empty-modules").apply{mkdirs()}
      val local=activity.nativeLocalBoot(access,File(root,"eboot.bin").absolutePath,emptyModules.absolutePath,store.saveRoot(game).absolutePath,store.saveRoot(game).absolutePath,"TEST00001")
      assertTrue(local,local.contains("status 0, retorno 42"))
      val boot=activity.nativeGuestBootProbe(access,store.saveRoot(game).absolutePath,"TEST00001")
      assertTrue(boot,boot.contains("status -6"))
      assertTrue(activity.nativeDiagnostics(3),activity.nativeDiagnostics(3).contains("nid=0xdeadbeef"))
      store.withAnalysisInput(game){input,modules,pfs->
        assertTrue(pfs);assertTrue(File(modules,"module-00-saf-sample.suprx").isFile);assertFalse(File(input.parentFile,"Data").exists())
        val rejected=activity.nativeLocalBoot(access,input.absolutePath,modules.absolutePath,store.saveRoot(game).absolutePath,store.saveRoot(game).absolutePath,"TEST00001")
        assertTrue(rejected,rejected.contains("module #1"))
        val report=activity.nativeDiagnostics(2)
        assertTrue(report,report.contains("loader=ok"));assertTrue(report,report.contains("module_candidates=1"))
        assertTrue(report,report.contains("pfs_metadata=present"));assertFalse(report,report.contains("TEST00001"))
        assertTrue(report,report.contains("runtime_loader=failed"));assertTrue(report,report.contains("runtime_link_status=rejected"))
        assertTrue(report,report.contains("decoded_instructions=2"))
        val unknown=File(input.parentFile,"unknown.elf").apply{writeBytes(ByteArray(128))}
        activity.nativeLocalBoot(access,unknown.absolutePath,modules.absolutePath,store.saveRoot(game).absolutePath,store.saveRoot(game).absolutePath,"TEST00001")
        val refused=activity.nativeDiagnostics(2)
        assertTrue(refused,refused.contains("loader=failed"));assertTrue(refused,refused.contains("cfg_status=unavailable_loader_rejected"))
        assertTrue(refused,refused.contains("runtime_reason=module #0"))
      }
    }}
  }finally{game.folder.deleteRecursively();root.deleteRecursively();store.saveRoot(game).deleteRecursively()}
 }
}
