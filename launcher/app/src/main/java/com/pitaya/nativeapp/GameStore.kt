package com.pitaya.nativeapp

import android.content.Context
import android.net.Uri
import android.provider.DocumentsContract
import java.io.File
import java.io.InputStream
import java.util.UUID
import org.json.JSONObject
import android.content.Intent
import android.util.AtomicFile
import java.security.MessageDigest
import java.util.zip.ZipInputStream

data class Game(val folder: File, val title: String, val tree:Uri?=null,val documentId:String?=null,val metadata:Map<String,String> = emptyMap())
class GameStore(private val context: Context) {
    private val root = File(context.filesDir, "games").apply { mkdirs() }
    fun list(): List<Game> = root.listFiles()?.filter { it.isDirectory && !it.name.startsWith(".") }
        ?.mapNotNull { dir -> runCatching {
            val record=File(dir,".pitaya-source.json")
            if(record.isFile){
                require(record.length()<=65536)
                val json=JSONObject(record.readText())
                val meta=json.getJSONObject("metadata")
                Game(dir,json.getString("title"),Uri.parse(json.getString("tree")),json.getString("document"),meta.keys().asSequence().associateWith{meta.getString(it)})
            }else if(File(dir,"eboot.bin").isFile)Game(dir,File(dir,".pitaya-title").takeIf{it.isFile}?.readText()?.take(120)?:dir.name) else null
        }.getOrNull() }?.sortedBy { it.title } ?: emptyList()
    fun metadata(game:Game)=if(game.tree!=null)game.metadata else VitaMetadata.read(File(game.folder,"sce_sys/param.sfo"))
    fun state(game:Game):String {
        if(game.tree!=null && context.contentResolver.persistedUriPermissions.none{it.uri==game.tree&&it.isReadPermission})return "ACESSO REVOGADO"
        return if(File(game.folder,".analysis-ok").isFile)"ANALISADO" else "IMPORTADO"
    }
    fun saveRoot(game:Game)=File(context.filesDir,"savedata/"+game.folder.name).apply{check(isDirectory||mkdirs());File(this,"savedata").mkdirs()}
    fun references(tree:Uri)=list().any{it.tree==tree}
    fun <T> withAnalysisInput(game:Game,block:(File,File,Boolean)->T):T{
        val work=File(context.cacheDir,"analysis-"+UUID.randomUUID()).apply{check(mkdirs())}
        try{
            val executable=File(work,"eboot.bin");val modules=File(work,"sce_module").apply{mkdirs()}
            var total=0L
            fun copy(input:InputStream,out:File){input.use{src->out.outputStream().use{dst->
                val buffer=ByteArray(65536);var size=0L
                while(true){val n=src.read(buffer);if(n<0)break;size+=n;total+=n;require(size<=256L*1024*1024&&total<=320L*1024*1024){"Limite de análise excedido"};dst.write(buffer,0,n)}
            }}}
            val pfs=if(game.tree!=null){
                val saf=SafGameAccess(context,game.tree,game.documentId!!)
                copy(saf.open("eboot.bin"),executable)
                saf.modules().forEachIndexed{i,node->copy(saf.open(node),File(modules,"module-$i.suprx"))}
                saf.hasPfs()
            }else{
                copy(File(game.folder,"eboot.bin").inputStream(),executable)
                val candidates=File(game.folder,"sce_module").listFiles()?.filter{it.isFile&&it.extension.equals("suprx",true)}?.sortedBy{it.name}.orEmpty()
                require(candidates.size<=7){"Limite de módulos: 7"}
                candidates.forEachIndexed{i,f->copy(f.inputStream(),File(modules,"module-$i.suprx"))}
                File(game.folder,"sce_pfs").isDirectory
            }
            if(pfs)File(work,".pfs-present").writeText("1")
            return block(executable,modules,pfs)
        }finally{work.deleteRecursively()}
    }

    private inner class Import(val staging: File) {
        var total = 0L
        var entries = 0
        fun target(name: String): File {
            require(++entries <= 40000) { "Too many entries" }
            require(name.isNotBlank() && !name.startsWith("/") && !name.contains('\\') && name.split('/').none { it == ".." || it == ".pitaya-title" }) { "Unsafe path" }
            val f = File(staging,name).canonicalFile
            require(f.path.startsWith(staging.canonicalPath + File.separator)) { "Path outside import directory" }
            return f
        }
        fun copy(input: InputStream, file: File) {
            require(!file.exists()) { "Duplicate entry" }
            file.parentFile?.mkdirs()
            file.outputStream().use { out ->
                val buf = ByteArray(64*1024)
                while (true) {
                    val n = input.read(buf)
                    if (n < 0) break
                    total += n
                    require(total <= 8L*1024*1024*1024) { "Import exceeds 8 GiB" }
                    out.write(buf,0,n)
                }
            }
        }
    }
    private fun transact(title: String, block: (Import)->Unit): Game {
        val id = UUID.randomUUID().toString()
        val staging = File(root,".import-$id")
        check(staging.mkdirs()) { "Cannot create import directory" }
        try {
            block(Import(staging))
            require(File(staging,"eboot.bin").isFile) { "Missing eboot.bin at root" }
            File(staging,".pitaya-title").writeText(title.take(120))
            val final = File(root,id)
            check(staging.renameTo(final)) { "Cannot finish import" }
            return Game(final,title.take(120))
        } finally {
            if(staging.exists()) staging.deleteRecursively()
        }
    }
    fun importVpk(input: InputStream, title: String): Game = transact(title) { state ->
        ZipInputStream(input.buffered()).use { zip ->
            while(true) {
                val entry = zip.nextEntry ?: break
                val out = state.target(entry.name.trimEnd('/'))
                if(entry.isDirectory) { check(out.isDirectory || out.mkdirs()) }
                else state.copy(zip,out)
                zip.closeEntry()
            }
        }
    }
    fun importTree(tree:Uri,title:String):Game {
        context.contentResolver.takePersistableUriPermission(tree,Intent.FLAG_GRANT_READ_URI_PERMISSION)
        return importTreeAt(tree,DocumentsContract.getTreeDocumentId(tree),title)
    }
    fun importTreeAt(tree:Uri,documentId:String,title:String):Game {
        val saf=SafGameAccess(context,tree,documentId)
        require(saf.find("eboot.bin")?.directory==false){"Selecione a pasta que contém eboot.bin"}
        val meta=saf.readMetadata()
        val display=meta["TITLE"]?.takeIf{it.isNotBlank()}?.take(120)?:title.take(120)
        val id=MessageDigest.getInstance("SHA-256").digest((tree.toString()+"\u0000"+documentId).toByteArray()).joinToString(""){"%02x".format(it)}
        val dir=File(root,"saf-"+id).apply{check(isDirectory||mkdirs())}
        val json=JSONObject().put("tree",tree.toString()).put("document",documentId).put("title",display).put("metadata",JSONObject(meta))
        val atomic=AtomicFile(File(dir,".pitaya-source.json"));val stream=atomic.startWrite()
        try{stream.write(json.toString().toByteArray());atomic.finishWrite(stream)}catch(e:Exception){atomic.failWrite(stream);throw e}
        return Game(dir,display,tree,documentId,meta)
    }
}
