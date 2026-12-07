package com.pitaya.nativeapp
import android.content.ContentProvider
import android.content.ContentValues
import android.database.Cursor
import android.database.MatrixCursor
import android.net.Uri
import android.os.ParcelFileDescriptor
import android.provider.DocumentsContract as Docs
import java.io.File

/** Debug-only, non-exported provider confined to original instrumentation fixtures. */
class SyntheticTreeProvider:ContentProvider(){
    override fun onCreate()=true
    private fun resolve(id:String):File{
        val root=File(context!!.filesDir,"synthetic-tree").canonicalFile
        require(id=="root"||id.startsWith("root/"))
        val file=if(id=="root")root else File(root,id.removePrefix("root/")).canonicalFile
        require(file==root||file.path.startsWith(root.path+File.separator))
        return file
    }
    override fun query(uri:Uri,projection:Array<out String>?,selection:String?,selectionArgs:Array<out String>?,sortOrder:String?):Cursor{
        val id=Docs.getDocumentId(uri)
        val folder=resolve(id)
        val cols=projection?.toList()?.toTypedArray()?:arrayOf(Docs.Document.COLUMN_DOCUMENT_ID,Docs.Document.COLUMN_DISPLAY_NAME,Docs.Document.COLUMN_MIME_TYPE)
        return MatrixCursor(cols).apply{
            for(file in folder.listFiles().orEmpty()){
                addRow(cols.map{when(it){
                    Docs.Document.COLUMN_DOCUMENT_ID->"$id/${file.name}"
                    Docs.Document.COLUMN_DISPLAY_NAME->file.name
                    Docs.Document.COLUMN_MIME_TYPE->if(file.isDirectory)Docs.Document.MIME_TYPE_DIR else "application/octet-stream"
                    Docs.Document.COLUMN_SIZE->file.length()
                    Docs.Document.COLUMN_LAST_MODIFIED->file.lastModified()
                    else->null
                }}.toTypedArray())
            }
        }
    }
    override fun openFile(uri:Uri,mode:String):ParcelFileDescriptor{
        require(mode=="r")
        return ParcelFileDescriptor.open(resolve(Docs.getDocumentId(uri)),ParcelFileDescriptor.MODE_READ_ONLY)
    }
    override fun getType(uri:Uri)="application/octet-stream"
    override fun insert(uri:Uri,values:ContentValues?):Uri?=throw UnsupportedOperationException()
    override fun delete(uri:Uri,selection:String?,selectionArgs:Array<out String>?)=throw UnsupportedOperationException()
    override fun update(uri:Uri,values:ContentValues?,selection:String?,selectionArgs:Array<out String>?)=throw UnsupportedOperationException()
}
