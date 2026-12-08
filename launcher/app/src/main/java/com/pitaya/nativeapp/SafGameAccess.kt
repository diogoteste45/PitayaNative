package com.pitaya.nativeapp

import android.content.Context
import android.net.Uri
import android.provider.DocumentsContract as Docs
import android.system.Os
import android.system.OsConstants
import java.io.FileNotFoundException
import java.io.InputStream

/** Read-only SAF backend: no guessed /storage path, no recursive copy. */
class SafGameAccess(context:Context,private val tree:Uri,private val root:String){
    private val resolver=context.contentResolver
    data class Node(val id:String,val name:String,val directory:Boolean,val size:Long=0,val modified:Long=0)
    private fun children(parent:String):List<Node>{
        val uri=Docs.buildChildDocumentsUriUsingTree(tree,parent)
        val cols=arrayOf(Docs.Document.COLUMN_DOCUMENT_ID,Docs.Document.COLUMN_DISPLAY_NAME,Docs.Document.COLUMN_MIME_TYPE,Docs.Document.COLUMN_SIZE,Docs.Document.COLUMN_LAST_MODIFIED)
        return resolver.query(uri,cols,null,null,null)?.use{c->buildList{
            while(c.moveToNext()){
                require(size<10000){"Limite de entradas"}
                val name=c.getString(1)
                if(name.isNotEmpty()&&name!="."&&name!=".."&&!name.contains('/')&&!name.contains('\\'))add(Node(c.getString(0),name,c.getString(2)==Docs.Document.MIME_TYPE_DIR,c.getLong(3).coerceAtLeast(0),c.getLong(4).coerceAtLeast(0)/1000))
            }
        }}?:throw FileNotFoundException("Pasta indisponível")
    }
    fun locateGameRoot():String{
        val found=mutableListOf<String>();var visited=0
        fun scan(id:String,depth:Int){
            require(++visited<=256){"Selecione uma pasta mais específica"}
            val nodes=children(id)
            if(nodes.any{!it.directory&&it.name.equals("eboot.bin",true)}){found.add(id);return}
            if(depth<3)for(node in nodes.filter{it.directory})scan(node.id,depth+1)
        }
        scan(root,0)
        require(found.size==1){if(found.isEmpty())"Nenhum eboot.bin encontrado na pasta" else "Vários jogos encontrados; selecione uma pasta de jogo"}
        return found.single()
    }
    fun find(path:String):Node?{
        if(path.isEmpty())return Node(root,"",true)
        require(path.length<=1024&&!path.startsWith("/")&&!path.contains('\\'))
        val parts=path.split('/')
        require(parts.size<=32&&parts.none{it.isEmpty()||it=="."||it==".."||it.contains('\u0000')})
        var parent=root
        var node:Node?=null
        for((index,part) in parts.withIndex()){
            val matches=children(parent).filter{it.name.equals(part,true)}
            require(matches.size<=1){"Nomes ambíguos na pasta"}
            node=matches.singleOrNull()?:return null
            if(index<parts.lastIndex&&!node.directory)return null
            parent=node.id
        }
        return node
    }
    fun open(node:Node):InputStream{
        if(node.directory)throw FileNotFoundException("Não é arquivo")
        return resolver.openInputStream(Docs.buildDocumentUriUsingTree(tree,node.id))?:throw FileNotFoundException("Arquivo indisponível")
    }
    fun open(path:String)=open(find(path)?:throw FileNotFoundException("Arquivo ausente"))
    fun readMetadata():Map<String,String> = runCatching{
        open("sce_sys/param.sfo").use{input->
            val bytes=java.io.ByteArrayOutputStream();val buf=ByteArray(8192)
            while(true){val n=input.read(buf);if(n<0)break;require(bytes.size()+n<=1048576);bytes.write(buf,0,n)}
            VitaMetadata.parse(bytes.toByteArray()).filterKeys{it in setOf("TITLE","TITLE_ID","APP_VER")}.mapValues{it.value.take(120)}
        }
    }.getOrDefault(emptyMap())
    fun modules():List<Node>{
        val dir=find("sce_module")?.takeIf{it.directory}?:return emptyList()
        return children(dir.id).filter{!it.directory&&it.name.endsWith(".suprx",true)}.sortedBy{it.name}.also{require(it.size<=32){"Limite de candidatos: 32"}}
    }
    fun sampleAssets():AssetSample{
        val sample=AssetSample();var dirs=0
        fun scan(id:String,depth:Int){
            if(depth>3||dirs>=32||sample.full)return
            dirs++
            for(node in children(id)){
                if(sample.full)break
                if(!AssetSample.include(node.name))continue
                if(node.directory)scan(node.id,depth+1) else sample.add{open(node)}
            }
        }
        scan(root,0);return sample
    }
    fun hasPfs()=find("sce_pfs")?.directory==true
    // JNI metadata only; no file bytes. Error is one negative errno.
    fun statReadOnly(path:String):LongArray=try{
        val node=find(path)
        if(node==null)longArrayOf(-OsConstants.ENOENT.toLong())
        else longArrayOf(if(node.directory)1 else 0,node.size,node.modified)
    }catch(_:SecurityException){longArrayOf(-OsConstants.EACCES.toLong())}catch(_:Exception){longArrayOf(-OsConstants.EINVAL.toLong())}
    // Flat string quadruples: name, directory flag, size, modified time. Error: one numeric field.
    fun listReadOnly(path:String):Array<String> = try{
        val node=find(path)
        if(node==null)arrayOf((-OsConstants.ENOENT).toString())
        else if(!node.directory)arrayOf((-OsConstants.ENOTDIR).toString())
        else{
            val entries=children(node.id);require(entries.size<=4096)
            entries.flatMap{listOf(it.name,if(it.directory)"1" else "0",it.size.toString(),it.modified.toString())}.toTypedArray()
        }
    }catch(_:SecurityException){arrayOf((-OsConstants.EACCES).toString())}catch(_:Exception){arrayOf((-OsConstants.EINVAL).toString())}
    fun openReadOnlyFd(path:String):Int=try{
        val node=find(path)
        if(node==null)-OsConstants.ENOENT
        else if(node.directory)-OsConstants.EISDIR
        else{
            val pfd=resolver.openFileDescriptor(Docs.buildDocumentUriUsingTree(tree,node.id),"r")
            if(pfd==null)-OsConstants.ENOENT
            else pfd.use{
                Os.lseek(it.fileDescriptor,0,OsConstants.SEEK_SET)
                it.detachFd()
            }
        }
    }catch(_:SecurityException){-OsConstants.EACCES}catch(_:FileNotFoundException){-OsConstants.ENOENT}catch(e:android.system.ErrnoException){-e.errno}catch(_:Exception){-OsConstants.EINVAL}
}
