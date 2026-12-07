package com.pitaya.nativeapp

import android.graphics.Bitmap
import android.graphics.BitmapFactory
import java.io.File
import java.io.InputStream
import java.io.ByteArrayOutputStream
import java.nio.ByteBuffer
import java.nio.ByteOrder

object VitaMetadata {
    fun read(file:File):Map<String,String> = runCatching {
        if(!file.isFile || file.length() !in 20L..1048576L) return emptyMap()
        parse(file.readBytes())
    }.getOrDefault(emptyMap())
    fun parse(bytes:ByteArray):Map<String,String> {
        require(bytes.size >= 20)
        val b=ByteBuffer.wrap(bytes).order(ByteOrder.LITTLE_ENDIAN)
        require(b.getInt(0)==0x46535000)
        val keyBase=b.getInt(8);val valueBase=b.getInt(12);val count=b.getInt(16)
        require(count in 0..2048 && keyBase>=20+count*16 && valueBase in keyBase..bytes.size)
        val result=linkedMapOf<String,String>()
        for(i in 0 until count) {
            val p=20+i*16
            val key=keyBase.toLong()+(b.getShort(p).toInt() and 0xffff)
            val format=b.getShort(p+2).toInt() and 0xffff
            val len=b.getInt(p+4)
            val offset=valueBase.toLong()+b.getInt(p+12).toLong()
            if(key<keyBase || key>=valueBase || len !in 1..65536 || offset<valueBase || offset+len>bytes.size)continue
            var end=key.toInt()
            while(end<valueBase && bytes[end]!=0.toByte())end++
            if(end==valueBase)continue
            val name=String(bytes,key.toInt(),end-key.toInt(),Charsets.UTF_8)
            if(format==0x0204)result[name]=String(bytes,offset.toInt(),len,Charsets.UTF_8).substringBefore('\u0000').trim()
        }
        return result
    }
    fun icon(folder:File):Bitmap? = runCatching {
        val sys=folder.listFiles()?.singleOrNull{it.isDirectory&&it.name.equals("sce_sys",true)}?:return null
        val file=sys.listFiles()?.singleOrNull{it.isFile&&it.name.equals("icon0.png",true)}?:return null
        icon(file.inputStream())
    }.getOrNull()
    fun icon(input:InputStream):Bitmap?=runCatching{
        val bytes=input.use{src->
            val out=ByteArrayOutputStream();val buf=ByteArray(8192)
            while(true){val n=src.read(buf);if(n<0)break;require(out.size()+n<=8*1024*1024);out.write(buf,0,n)}
            out.toByteArray()
        }
        val o=BitmapFactory.Options().apply{inJustDecodeBounds=true}
        BitmapFactory.decodeByteArray(bytes,0,bytes.size,o)
        if(o.outWidth !in 1..8192||o.outHeight !in 1..8192)return null
        var sample=1
        while(o.outWidth/sample>256||o.outHeight/sample>256)sample*=2
        BitmapFactory.decodeByteArray(bytes,0,bytes.size,BitmapFactory.Options().apply{inSampleSize=sample})
    }.getOrNull()
}
