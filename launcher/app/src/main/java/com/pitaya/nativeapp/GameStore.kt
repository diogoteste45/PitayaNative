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
import java.util.zip.ZipFile
import java.util.zip.CRC32
import java.util.Locale
import java.io.BufferedInputStream
import org.apache.commons.compress.archivers.sevenz.SevenZFile

data class Game(val folder: File, val title: String, val tree:Uri?=null,val documentId:String?=null,val metadata:Map<String,String> = emptyMap())
class GameStore(private val context: Context) {
    private val root = File(context.filesDir, "games").apply { mkdirs() }
    private val engineAppRoot = File(context.filesDir, "vita-runtime/vita/ux0/app")
    fun list(): List<Game> {
        val installed = installedEngineGames()
        val installedIds = installed.mapTo(mutableSetOf()) { it.folder.name.uppercase(Locale.ROOT) }
        val remaining = legacyGames().filter { game ->
            metadata(game)["TITLE_ID"]?.uppercase(Locale.ROOT) !in installedIds
        }
        return (installed + remaining).sortedBy { it.title }
    }

    private fun installedEngineGames(): List<Game> =
        engineAppRoot.listFiles().orEmpty().mapNotNull { folder ->
            if (!folder.isDirectory || !File(folder, "eboot.bin").isFile) return@mapNotNull null
            val title = VitaMetadata.read(File(folder, "sce_sys/param.sfo"))["TITLE"]
            Game(folder, title?.takeIf { it.isNotBlank() } ?: folder.name)
        }

    private fun legacyGames(): List<Game> = root.listFiles()?.filter { it.isDirectory && !it.name.startsWith(".") }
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
        return if(File(game.folder,".analysis-ok").isFile)"ANALISADO" else if(File(game.folder,".unknown-executable").isFile)"EXECUTÁVEL NÃO RECONHECIDO" else "IMPORTADO"
    }
    fun icon(game:Game):android.graphics.Bitmap?=if(game.tree==null)VitaMetadata.icon(game.folder) else runCatching{
        VitaMetadata.icon(SafGameAccess(context,game.tree,game.documentId!!).open("sce_sys/icon0.png"))
    }.getOrNull()
    fun updateExecutableState(game:Game,known:Boolean){
        val marker=File(game.folder,".unknown-executable")
        if(known)marker.delete() else {marker.writeText("unknown");File(game.folder,".analysis-ok").delete()}
    }
    fun saveRoot(game:Game)=File(context.filesDir,"savedata/"+game.folder.name).apply{check(isDirectory||mkdirs());File(this,"savedata").mkdirs()}
    fun references(tree:Uri)=list().any{it.tree==tree}
    // Explicit local executable selection; never modify, replace or decrypt
    // the source executable. The native loader still validates every segment.
    private fun checkedExecutablePath(path:String):String {
        require(path.length in 1..512 && !path.startsWith("/") && path.none { it.code == 92 || it.code == 0 }) {"Caminho de executável inválido"}
        val parts=path.split('/')
        require(parts.size<=16&&parts.none{it.isEmpty()||it.startsWith(".")||it.any{c->c.code<32}}){"Caminho de executável inválido"}
        require(parts.last().substringAfterLast('.',"").lowercase(Locale.ROOT) in setOf("bin","elf","self")){"Escolha um arquivo BIN, ELF ou SELF"}
        return path
    }
    fun selectedExecutable(game:Game):String {
        val marker=File(game.folder,".pitaya-executable")
        if(!marker.isFile)return "eboot.bin"
        require(marker.length()<=2048){"Seleção inválida"}
        return checkedExecutablePath(marker.readText())
    }
    private fun openExecutable(game:Game,path:String):InputStream {
        val relative=checkedExecutablePath(path)
        if(game.tree!=null)return SafGameAccess(context,game.tree,game.documentId!!).open(relative)
        val file=File(game.folder,relative).canonicalFile
        require(file.path.startsWith(game.folder.canonicalPath+File.separator)&&file.isFile){"Executável não encontrado"}
        return file.inputStream()
    }
    fun selectExecutable(game:Game,path:String){
        val relative=checkedExecutablePath(path.trim())
        require(knownHeader(openExecutable(game,relative))){"Arquivo não reconhecido como ELF/SELF"}
        val marker=File(game.folder,".pitaya-executable")
        if(relative=="eboot.bin")marker.delete() else {
            val atomic=AtomicFile(marker);val stream=atomic.startWrite()
            try{stream.write(relative.toByteArray(Charsets.UTF_8));atomic.finishWrite(stream)}
            catch(e:Exception){atomic.failWrite(stream);throw e}
        }
        File(game.folder,".analysis-ok").delete()
        File(game.folder,".pitaya-analysis-status").delete()
        File(game.folder,".unknown-executable").delete()
    }
    fun <T> withAnalysisInput(game:Game,block:(File,File,Boolean)->T):T{
        val work=File(context.cacheDir,"analysis-"+UUID.randomUUID()).apply{check(mkdirs())}
        try{
            val executable=File(work,"eboot.bin");val modules=File(work,"sce_module").apply{mkdirs()}
            var total=0L
            fun copy(input:InputStream,out:File){input.use{src->out.outputStream().use{dst->
                val buffer=ByteArray(65536);var size=0L
                while(true){val n=src.read(buffer);if(n<0)break;size+=n;total+=n;require(size<=256L*1024*1024&&total<=320L*1024*1024){"Limite de análise excedido"};dst.write(buffer,0,n)}
            }}}
            fun staged(i:Int,source:String,name:String):File { val safe=name.map{if(it in 'a'..'z'||it in 'A'..'Z'||it in '0'..'9'||it in ".-_")it else '_'}.joinToString("");return File(modules,"module-"+i.toString().padStart(2,'0')+"-"+source+"-"+(if(safe.length<=120)safe else safe.substringBeforeLast(".").take(114)+".suprx")) }
            val chosen=selectedExecutable(game)
            val pfs=if(game.tree!=null){
                val saf=SafGameAccess(context,game.tree,game.documentId!!)
                copy(saf.open(chosen),executable)
                val seen=HashSet<String>();saf.modules().forEachIndexed{i,node->copy(saf.open(node),staged(i,if(seen.add(node.id))"saf" else "saf-repeat",node.name))}
                runCatching{File(work,".asset-probe").writeText(saf.sampleAssets().toString())}
                saf.hasPfs()
            }else{
                copy(openExecutable(game,chosen),executable)
                val candidates=File(game.folder,"sce_module").listFiles()?.filter{it.isFile&&it.extension.equals("suprx",true)}?.sortedBy{it.name}.orEmpty()
                require(candidates.size<=32){"Limite de candidatos: 32"}
                candidates.forEachIndexed{i,f->copy(f.inputStream(),staged(i,"folder",f.name))}
                runCatching{File(work,".asset-probe").writeText(AssetSample.local(game.folder).toString())}
                File(game.folder,"sce_pfs").isDirectory
            }
            if(pfs)File(work,".pfs-present").writeText("1")
            return block(executable,modules,pfs)
        }finally{work.deleteRecursively()}
    }

    private inner class Import(val staging: File) {
        var total = 0L
        var entries = 0
        private val names=HashMap<String,String>()
        private val explicit=HashSet<String>()
        fun target(name: String): File {
            require(++entries <= 40000) { "Too many entries" }
            require(name.isNotBlank() && !name.startsWith("/") && !name.contains('\\') && name.split('/').none { it.isEmpty() || it == ".." || it == "." || it.startsWith(".pitaya-") || it == ".analysis-ok" || it == ".unknown-executable" }) { "Unsafe path" }
            val components=name.split('/')
            require(name.length<=1024&&components.size<=32&&!name.contains('\u0000')){"Caminho inválido"}
            for(i in components.indices){
                val prefix=components.take(i+1).joinToString("/")
                val key=prefix.lowercase(Locale.ROOT)
                val previous=names.putIfAbsent(key,prefix)
                require(previous==null||previous==prefix){"Nomes ambíguos no pacote"}
            }
            require(explicit.add(name)){"Entrada duplicada no pacote"}
            val f = File(staging,name).canonicalFile
            require(f.path.startsWith(staging.canonicalPath + File.separator)) { "Path outside import directory" }
            return f
        }
        fun copy(input: InputStream, file: File, expectedSize:Long=-1, expectedCrc:Long=-1) {
            require(!file.exists()) { "Duplicate entry" }
            require(expectedSize<0||expectedSize<=8L*1024*1024*1024-total){"Pacote excede 8 GiB"}
            file.parentFile?.mkdirs()
            val crc=CRC32();var size=0L
            file.outputStream().use { out ->
                val buf = ByteArray(64*1024)
                while (true) {
                    val n = input.read(buf)
                    if (n < 0) break
                    total += n;size+=n;crc.update(buf,0,n)
                    require(expectedSize<0||size<=expectedSize){"Tamanho ZIP inválido"}
                    require(total <= 8L*1024*1024*1024) { "Import exceeds 8 GiB" }
                    out.write(buf,0,n)
                }
            }
            require(expectedSize<0||size==expectedSize){"Arquivo incompleto"}
            require(expectedCrc<0||crc.value==expectedCrc){"CRC inválido: pacote corrompido"}
        }
    }
    private fun transact(title: String, block: (Import)->Unit): Game {
        val id = UUID.randomUUID().toString()
        val staging = File(root,".import-$id")
        check(staging.mkdirs()) { "Cannot create import directory" }
        try {
            block(Import(staging))
            val candidate=locateGameRoot(staging)
            // Normalize the conventional root names only; retain the original asset tree.
            for(name in listOf("eboot.bin","data","sce_sys","sce_module","sce_pfs")){
                val matches=candidate.listFiles().orEmpty().filter{it.name.equals(name,true)}
                require(matches.size<=1){"Nomes de arquivos ambíguos"}
                val f=matches.singleOrNull()?:continue
                if(f.name!=name)check(f.renameTo(File(candidate,name))){"Não foi possível normalizar a pasta"}
            }
            val sys=File(candidate,"sce_sys")
            for(name in listOf("param.sfo","icon0.png")){
                val f=sys.listFiles()?.singleOrNull{it.isFile&&it.name.equals(name,true)}?:continue
                if(f.name!=name)check(f.renameTo(File(sys,name))){"Não foi possível normalizar metadados"}
            }
            val meta=VitaMetadata.read(File(candidate,"sce_sys/param.sfo"))
            val display=meta["TITLE"]?.takeIf{it.isNotBlank()}?.take(120)?:title.take(120)
            if(!knownHeader(File(candidate,"eboot.bin").inputStream()))File(candidate,".unknown-executable").writeText("unknown")
            File(candidate,".pitaya-title").writeText(display)
            val final = File(root,id)
            check(candidate.renameTo(final)) { "Cannot finish import" }
            return Game(final,display)
        } finally {
            if(staging.exists()) staging.deleteRecursively()
        }
    }
    private fun locateGameRoot(staging:File):File{
        val candidates=mutableListOf<File>()
        fun walk(dir:File,depth:Int){
            val children=dir.listFiles().orEmpty()
            if(children.any{it.isFile&&it.name.equals("eboot.bin",true)}){
                candidates.add(dir);return
            }
            if(depth<4)children.filter{it.isDirectory}.forEach{walk(it,depth+1)}
        }
        walk(staging,0)
        require(candidates.size==1){"O pacote deve conter exatamente uma pasta de jogo com eboot.bin"}
        return candidates.single()
    }
    fun knownHeader(input:InputStream):Boolean=input.use{
        val bytes=ByteArray(4);var offset=0
        while(offset<4){val n=it.read(bytes,offset,4-offset);if(n<=0)return false;offset+=n}
        bytes.contentEquals(byteArrayOf(0x7f,0x45,0x4c,0x46))||bytes.contentEquals(byteArrayOf(0x53,0x43,0x45,0))
    }
    fun importVpk(input: InputStream, title: String): Game = importArchive(input,title)
    fun importArchive(input:InputStream,title:String):Game = BufferedInputStream(input).use { source ->
        source.mark(8);val header=ByteArray(6);var got=0
        while(got<header.size){val n=source.read(header,got,header.size-got);if(n<=0)break;got+=n}
        source.reset()
        val seven=got==6&&header.contentEquals(byteArrayOf(0x37,0x7a,0xbc.toByte(),0xaf.toByte(),0x27,0x1c))
        val zip=got>=4&&header[0]==0x50.toByte()&&header[1]==0x4b.toByte()&&header[2]==3.toByte()&&header[3]==4.toByte()
        require(seven||zip){"Formato de pacote desconhecido: use ZIP, VPK ou 7z"}
        // Both formats need a complete, seekable archive; ZIP central directory
        // validation prevents committing a truncated streaming ZIP as installed.
        val temp=File.createTempFile("pitaya-archive-",if(zip)".zip" else ".7z",context.cacheDir)
        try{
            temp.outputStream().use{out->
                val buf=ByteArray(65536);var total=0L
                while(true){val n=source.read(buf);if(n<0)break;total+=n;require(total<=8L*1024*1024*1024){"Pacote excede 8 GiB"};out.write(buf,0,n)}
            }
            // Inspect only executable magic before creating any installation files.
            // Unknown format must not waste time extracting large game assets.
            if(zip){
                ZipFile(temp).use{archive->
                    require(archive.size() in 1..40000){"Quantidade de entradas inválida"}
                    val entries=archive.entries()
                    var executable:java.util.zip.ZipEntry?=null
                    while(entries.hasMoreElements()){
                        val entry=entries.nextElement()
                        if(!entry.isDirectory&&entry.name.substringAfterLast('/').equals("eboot.bin",true)){
                            require(executable==null){"Mais de um executável no pacote"}
                            executable=entry
                        }
                    }
                    val entry=requireNotNull(executable){"Nenhum eboot.bin encontrado"}
                    require(knownHeader(archive.getInputStream(entry))){"Instalação interrompida antes da extração: eboot.bin não é ELF/SELF reconhecido. Use arquivos já legíveis."}
                }
            }else{
                SevenZFile.builder().setFile(temp).setMaxMemoryLimitKiB(65536).get().use{archive->
                    val entries=archive.entries
                    var count=0;var matches=0
                    for(entry in entries){
                        require(++count<=40000){"Quantidade de entradas inválida"}
                        if(!entry.isDirectory&&entry.name.orEmpty().substringAfterLast('/').equals("eboot.bin",true))matches++
                    }
                    require(matches==1){"O pacote deve conter exatamente um eboot.bin"}
                    while(true){
                        val entry=archive.nextEntry?:error("Nenhum eboot.bin encontrado")
                        if(!entry.isDirectory&&entry.name.orEmpty().substringAfterLast('/').equals("eboot.bin",true)){
                            require(knownHeader(object:InputStream(){
                                override fun read():Int=archive.read()
                                override fun read(b:ByteArray,off:Int,len:Int):Int=archive.read(b,off,len)
                            })){"Instalação interrompida antes da extração: eboot.bin não é ELF/SELF reconhecido. Use arquivos já legíveis."}
                            break
                        }
                    }
                }
            }
            transact(title){state->
                if(zip){
                    ZipFile(temp).use{archive->
                        require(archive.size() in 1..40000){"Quantidade de entradas inválida"}
                        val entries=archive.entries()
                        while(entries.hasMoreElements()){
                            val entry=entries.nextElement()
                            val name=entry.name.trimEnd('/')
                            val out=state.target(name)
                            if(entry.isDirectory){
                                require(entry.size==0L){"Diretório ZIP inválido"}
                                check(out.isDirectory||out.mkdirs())
                            }else{
                                require(entry.size>=0&&entry.crc>=0){"Metadados ZIP incompletos"}
                                archive.getInputStream(entry).use{state.copy(it,out,entry.size,entry.crc)}
                            }
                        }
                    }
                }else{
                    SevenZFile.builder().setFile(temp).setMaxMemoryLimitKiB(65536).get().use{archive->
                        while(true){
                            val entry=archive.nextEntry?:break
                            require(!entry.isAntiItem){"Entrada 7z não suportada"}
                            val out=state.target(entry.name.trimEnd('/'))
                            if(entry.isDirectory)check(out.isDirectory||out.mkdirs())
                            else state.copy(object:InputStream(){
                                override fun read():Int=archive.read()
                                override fun read(b:ByteArray,off:Int,len:Int):Int=archive.read(b,off,len)
                            },out,entry.size)
                        }
                    }
                }
            }
        }finally{temp.delete()}
    }
    fun importTree(tree:Uri,title:String):Game {
        context.contentResolver.takePersistableUriPermission(tree,Intent.FLAG_GRANT_READ_URI_PERMISSION)
        val rootId=DocumentsContract.getTreeDocumentId(tree)
        return importTreeAt(tree,SafGameAccess(context,tree,rootId).locateGameRoot(),title)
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
        val game=Game(dir,display,tree,documentId,meta)
        updateExecutableState(game,knownHeader(saf.open("eboot.bin")))
        return game
    }
}
