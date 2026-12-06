package com.pitaya.nativeapp

import android.content.Context
import android.net.Uri
import android.provider.DocumentsContract
import java.io.File
import java.io.InputStream
import java.util.UUID
import java.util.zip.ZipInputStream

data class Game(val folder: File, val title: String)
class GameStore(private val context: Context) {
    private val root = File(context.filesDir, "games").apply { mkdirs() }
    fun list(): List<Game> = root.listFiles()?.filter { it.isDirectory && !it.name.startsWith(".") && File(it,"eboot.bin").isFile }
        ?.map { Game(it, File(it,".pitaya-title").takeIf { f -> f.isFile }?.readText()?.take(120) ?: it.name) }
        ?.sortedBy { it.title } ?: emptyList()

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
    fun importTree(tree: Uri,title: String): Game = importTreeAt(tree,DocumentsContract.getTreeDocumentId(tree),title)
    fun importTreeAt(tree: Uri,documentId:String,title:String):Game = transact(title) { state ->
        val resolver=context.contentResolver
        fun walk(parent: String,prefix: String,depth: Int) {
            require(depth<32) { "Directory nesting limit" }
            val children=DocumentsContract.buildChildDocumentsUriUsingTree(tree,parent)
            val cols=arrayOf(DocumentsContract.Document.COLUMN_DOCUMENT_ID,DocumentsContract.Document.COLUMN_DISPLAY_NAME,DocumentsContract.Document.COLUMN_MIME_TYPE)
            resolver.query(children,cols,null,null,null)?.use { cursor ->
                while(cursor.moveToNext()) {
                    val id=cursor.getString(0)
                    val name=cursor.getString(1)
                    require(!name.contains('/') && name!="." && name!="..")
                    val path=if(prefix.isEmpty()) name else "$prefix/$name"
                    val out=state.target(path)
                    if(cursor.getString(2)==DocumentsContract.Document.MIME_TYPE_DIR) {
                        check(out.mkdirs());walk(id,path,depth+1)
                    } else {
                        val uri=DocumentsContract.buildDocumentUriUsingTree(tree,id)
                        resolver.openInputStream(uri)?.use { state.copy(it,out) } ?: error("Cannot read $name")
                    }
                }
            } ?: error("Cannot list directory")
        }
        walk(documentId,"",0)
    }
}
