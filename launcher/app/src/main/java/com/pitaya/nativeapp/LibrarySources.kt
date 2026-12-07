package com.pitaya.nativeapp

import android.content.Context
import android.content.Intent
import android.net.Uri
import android.provider.DocumentsContract

class LibrarySources(private val context:Context,private val store:GameStore){
    private val prefs=context.getSharedPreferences("pitaya_sources",Context.MODE_PRIVATE)
    private val resolver=context.contentResolver
    fun entries()=prefs.getStringSet("folders",emptySet()).orEmpty().sorted()
    fun labels()=entries().map{runCatching{DocumentsContract.getTreeDocumentId(Uri.parse(it))}.getOrDefault(it)}
    fun add(uri:Uri){
        resolver.takePersistableUriPermission(uri,Intent.FLAG_GRANT_READ_URI_PERMISSION)
        prefs.edit().putStringSet("folders",entries().toSet()+uri.toString()).apply()
    }
    fun remove(value:String){
        prefs.edit().putStringSet("folders",entries().toSet()-value).apply()
        if(!store.references(Uri.parse(value)))runCatching{resolver.releasePersistableUriPermission(Uri.parse(value),Intent.FLAG_GRANT_READ_URI_PERMISSION)}
    }
    private data class Entry(val id:String,val name:String,val directory:Boolean)
    private fun children(tree:Uri,parent:String):List<Entry>{
        val uri=DocumentsContract.buildChildDocumentsUriUsingTree(tree,parent)
        val cols=arrayOf(DocumentsContract.Document.COLUMN_DOCUMENT_ID,DocumentsContract.Document.COLUMN_DISPLAY_NAME,DocumentsContract.Document.COLUMN_MIME_TYPE)
        return resolver.query(uri,cols,null,null,null)?.use{c->
            buildList{while(c.moveToNext()){require(size<10000){"Limite de arquivos na pasta"};add(Entry(c.getString(0),c.getString(1),c.getString(2)==DocumentsContract.Document.MIME_TYPE_DIR))}}
        }?:error("Não foi possível listar a pasta")
    }
    fun scan():String{
        val seen=prefs.getStringSet("imported",emptySet()).orEmpty().toMutableSet()
        var count=0;var failures=0
        fun importOnce(key:String,run:()->Unit){
            if(key in seen)return
            try{run();seen.add(key);prefs.edit().putStringSet("imported",seen.toSet()).apply();count++}catch(e:Exception){failures++}
        }
        for(value in entries()){
            try{
                val tree=Uri.parse(value);val root=DocumentsContract.getTreeDocumentId(tree)
                val files=children(tree,root)
                if(files.any{!it.directory&&it.name.equals("eboot.bin",true)}){
                    importOnce("$value|$root"){store.importTree(tree,root.substringAfterLast('/').substringAfterLast(':'))}
                    continue
                }
                for(entry in files){
                    val key="$value|${entry.id}"
                    if(key in seen)continue
                    if(!entry.directory&&listOf(".vpk",".zip",".7z").any{entry.name.endsWith(it,true)}){
                        importOnce(key){
                            val uri=DocumentsContract.buildDocumentUriUsingTree(tree,entry.id)
                            val input=resolver.openInputStream(uri)?:error("Não foi possível abrir VPK")
                            input.use{store.importArchive(it,entry.name)}
                        }
                    }else if(entry.directory){
                        try{
                            if(children(tree,entry.id).any{!it.directory&&it.name.equals("eboot.bin",true)})
                                importOnce(key){store.importTreeAt(tree,entry.id,entry.name)}
                        }catch(e:Exception){failures++}
                    }
                }
            }catch(e:Exception){failures++}
        }
        return "Busca concluída: $count novos jogos • $failures erros"
    }
}
