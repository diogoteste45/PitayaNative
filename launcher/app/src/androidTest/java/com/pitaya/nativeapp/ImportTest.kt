package com.pitaya.nativeapp

import android.view.View
import androidx.test.core.app.ActivityScenario
import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.platform.app.InstrumentationRegistry
import org.junit.Assert.*
import org.junit.Test
import org.junit.runner.RunWith
import java.io.ByteArrayInputStream
import java.io.ByteArrayOutputStream
import java.util.zip.ZipEntry
import java.util.zip.ZipOutputStream
import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.io.File
import org.apache.commons.compress.archivers.sevenz.SevenZOutputFile
import org.apache.commons.compress.archivers.sevenz.SevenZArchiveEntry

@RunWith(AndroidJUnit4::class)
class ImportTest {
    private fun fixture():ByteArray {
        val b=ByteBuffer.allocate(128).order(ByteOrder.LITTLE_ENDIAN)
        b.putInt(0,0x464c457f)
        b.put(4,1.toByte());b.put(5,1.toByte());b.put(6,1.toByte())
        b.putShort(16,2.toShort());b.putShort(18,40.toShort());b.putInt(20,1)
        b.putInt(24,0x1000);b.putInt(28,52);b.putShort(40,52.toShort());b.putShort(42,32.toShort());b.putShort(44,1.toShort())
        b.putInt(52,1);b.putInt(56,96);b.putInt(60,0x1000);b.putInt(68,8);b.putInt(72,8);b.putInt(76,5)
        b.putInt(96,0xe3a0002a.toInt());b.putInt(100,0xe12fff1e.toInt())
        return b.array()
    }
    private fun zip(name:String):ByteArray {
        val out=ByteArrayOutputStream()
        ZipOutputStream(out).use {it.putNextEntry(ZipEntry(name));it.write(fixture());it.closeEntry()}
        return out.toByteArray()
    }
    @Test fun importAndShowGame() {
        val context=InstrumentationRegistry.getInstrumentation().targetContext
        val store=GameStore(context)
        val game=store.importVpk(ByteArrayInputStream(zip("eboot.bin")),"Synthetic Vita test")
        try {
            assertTrue(game.folder.resolve("eboot.bin").isFile)
            assertTrue(store.list().any {it.folder==game.folder})
            ActivityScenario.launch(MainActivity::class.java).use { scenario ->
                scenario.onActivity {activity ->
                    val views=ArrayList<View>()
                    activity.window.decorView.findViewsWithText(views,"Synthetic Vita test",View.FIND_VIEWS_WITH_TEXT)
                    assertTrue("imported title is visible",views.isNotEmpty())
                }
            }
        } finally {game.folder.deleteRecursively()}
    }
    @Test fun nestedZipAndSevenZImport(){
        val context=InstrumentationRegistry.getInstrumentation().targetContext
        val store=GameStore(context)
        val zipGame=store.importArchive(ByteArrayInputStream(zip("app/TEST00001/eboot.bin")),"Nested ZIP fixture")
        try{assertTrue(File(zipGame.folder,"eboot.bin").isFile)}finally{zipGame.folder.deleteRecursively()}
        val file=File.createTempFile("original-fixture-",".7z",context.cacheDir)
        try{
            SevenZOutputFile(file).use{archive->
                for((name,bytes) in listOf("app/TEST00001/eboot.bin" to fixture(),"app/TEST00001/data/fixture.txt" to "original".toByteArray())){
                    val entry=SevenZArchiveEntry().apply{this.name=name;size=bytes.size.toLong()}
                    archive.putArchiveEntry(entry);archive.write(bytes);archive.closeArchiveEntry()
                }
            }
            val game=file.inputStream().use{store.importArchive(it,"Nested 7z fixture")}
            try{assertTrue(File(game.folder,"eboot.bin").isFile);assertEquals("original",File(game.folder,"data/fixture.txt").readText())}finally{game.folder.deleteRecursively()}
        }finally{file.delete()}
    }
    @Test fun fullZipInstallAndRollback(){
        val context=InstrumentationRegistry.getInstrumentation().targetContext
        val store=GameStore(context)
        val before=store.list().map{it.folder}.toSet()
        val out=ByteArrayOutputStream()
        val s=ByteBuffer.allocate(128).order(ByteOrder.LITTLE_ENDIAN)
        s.putInt(0,0x46535000);s.putInt(8,52);s.putInt(12,72);s.putInt(16,2)
        s.putShort(20,0.toShort());s.putShort(22,0x0204.toShort());s.putInt(24,7);s.putInt(28,8);s.putInt(32,0)
        s.putShort(36,6.toShort());s.putShort(38,0x0204.toShort());s.putInt(40,10);s.putInt(44,12);s.putInt(48,8)
        s.position(52);s.put("TITLE\u0000TITLE_ID\u0000".toByteArray());s.position(72);s.put("Pitaya\u0000".toByteArray());s.position(80);s.put("TEST00001\u0000".toByteArray())
        val png=ByteArrayOutputStream()
        val bitmap=android.graphics.Bitmap.createBitmap(32,32,android.graphics.Bitmap.Config.ARGB_8888)
        bitmap.eraseColor(android.graphics.Color.CYAN)
        assertTrue(bitmap.compress(android.graphics.Bitmap.CompressFormat.PNG,100,png));bitmap.recycle()
        val files=mapOf("EBOOT.BIN" to fixture(),"sce_sys/PARAM.SFO" to s.array(),"sce_sys/ICON0.PNG" to png.toByteArray(),
            "sce_module/fixture.suprx" to fixture(),"data/texture.bin" to "original texture".toByteArray(),"sce_pfs/fixture.txt" to "metadata only".toByteArray())
        ZipOutputStream(out).use{archive->
            for((name,bytes) in files){
                archive.putNextEntry(ZipEntry("app/TEST00001/"+name));archive.write(bytes);archive.closeEntry()
            }
        }
        val bytes=out.toByteArray()
        val game=store.importArchive(ByteArrayInputStream(bytes),"fallback")
        try{
            assertEquals("Pitaya",game.title);assertEquals("TEST00001",store.metadata(game)["TITLE_ID"])
            assertEquals("IMPORTADO",store.state(game))
            assertArrayEquals(fixture(),File(game.folder,"eboot.bin").readBytes())
            assertEquals("original texture",File(game.folder,"data/texture.bin").readText())
            val icon=store.icon(game);assertNotNull(icon);assertEquals(android.graphics.Color.CYAN,icon!!.getPixel(0,0));icon.recycle()
            store.withAnalysisInput(game){input,modules,pfs->
                assertArrayEquals(fixture(),input.readBytes());assertTrue(File(modules,"module-00-folder-fixture.suprx").isFile);assertTrue(pfs)
            }
        }finally{game.folder.deleteRecursively()}
        try{
            store.importArchive(ByteArrayInputStream(bytes.copyOf(bytes.size-22)),"truncated");fail("truncated ZIP accepted")
        }catch(expected:java.io.IOException){}
        assertEquals(before,store.list().map{it.folder}.toSet())
        assertFalse(File(context.filesDir,"games").listFiles().orEmpty().any{it.name.startsWith(".import-")})
    }
    @Test fun explicitAlternateExecutableSelectionPreservesSource(){
        val context=InstrumentationRegistry.getInstrumentation().targetContext
        val store=GameStore(context)
        val game=store.importVpk(ByteArrayInputStream(zip("eboot.bin")),"Alternate fixture")
        try {
            val original=File(game.folder,"eboot.bin").readBytes()
            val alternate=fixture().also{it[96]=0x2b}
            File(game.folder,"backup").mkdirs()
            File(game.folder,"backup/other.bin").writeBytes(alternate)
            assertEquals("eboot.bin",store.selectedExecutable(game))
            store.selectExecutable(game,"backup/other.bin")
            assertEquals("backup/other.bin",store.selectedExecutable(game))
            store.withAnalysisInput(game){input,_,_->assertArrayEquals(alternate,input.readBytes())}
            assertArrayEquals(original,File(game.folder,"eboot.bin").readBytes())
            for(path in listOf("../other.bin","/other.bin","backup/../eboot.bin","missing.bin","backup/.hidden.bin")){
                try{store.selectExecutable(game,path);fail("invalid selection accepted")}catch(expected:Exception){}
            }
            assertEquals("backup/other.bin",store.selectedExecutable(game))
            store.selectExecutable(game,"eboot.bin")
            store.withAnalysisInput(game){input,_,_->assertArrayEquals(original,input.readBytes())}
        }finally{game.folder.deleteRecursively()}
    }
    @Test fun unknownExecutableRejectedBeforeInstallation(){
        val context=InstrumentationRegistry.getInstrumentation().targetContext
        val store=GameStore(context)
        val root=File(context.filesDir,"games")
        val before=root.listFiles().orEmpty().map{it.name}.toSet()
        val out=ByteArrayOutputStream()
        ZipOutputStream(out).use{archive->
            archive.putNextEntry(ZipEntry("app/TEST00001/data/fixture.bin"));archive.write(ByteArray(1024*1024));archive.closeEntry()
            archive.putNextEntry(ZipEntry("app/TEST00001/eboot.bin"));archive.write(ByteArray(128){0x5a.toByte()});archive.closeEntry()
        }
        try{
            store.importArchive(ByteArrayInputStream(out.toByteArray()),"Unknown fixture");fail("unknown executable installed")
        }catch(expected:IllegalArgumentException){assertTrue(expected.message.orEmpty().contains("antes da extração"))}
        assertEquals(before,root.listFiles().orEmpty().map{it.name}.toSet())
        val file=File.createTempFile("unknown-fixture-",".7z",context.cacheDir)
        try{
            SevenZOutputFile(file).use{archive->
                val entry=SevenZArchiveEntry().apply{name="app/TEST00001/eboot.bin";size=128}
                archive.putArchiveEntry(entry);archive.write(ByteArray(128){0x5a.toByte()});archive.closeArchiveEntry()
            }
            try{
                file.inputStream().use{store.importArchive(it,"Unknown 7z fixture")};fail("unknown 7z executable installed")
            }catch(expected:IllegalArgumentException){assertTrue(expected.message.orEmpty().contains("antes da extração"))}
            assertEquals(before,root.listFiles().orEmpty().map{it.name}.toSet())
        }finally{file.delete()}
    }
    @Test fun rejectTraversal() {
        val context=InstrumentationRegistry.getInstrumentation().targetContext
        val store=GameStore(context)
        try {store.importVpk(ByteArrayInputStream(zip("../escape")),"bad");fail("unsafe archive accepted")}
        catch(expected:IllegalArgumentException) { }
        catch(expected:java.util.zip.ZipException) { }
    }
}
