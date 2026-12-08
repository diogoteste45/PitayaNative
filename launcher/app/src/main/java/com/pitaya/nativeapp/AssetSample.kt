package com.pitaya.nativeapp

import java.io.File
import java.io.InputStream
import java.nio.file.Files

/** A tiny read-only magic check, not a PFS decryptor or an encryption detector. */
class AssetSample {
    private var recognized=0
    private var unknown=0
    private var errors=0
    val full get()=recognized+unknown+errors>=16
    fun add(open:()->InputStream){
        if(full)return
        try{
            val b=open().use{stream->
                val bytes=ByteArray(12);var got=0
                while(got<bytes.size){val n=stream.read(bytes,got,bytes.size-got);if(n<=0)break;got+=n}
                bytes.copyOf(got)
            }
            fun starts(vararg v:Int)=b.size>=v.size&&v.indices.all{(b[it].toInt() and 255)==v[it]}
            if(starts(137,80,78,71,13,10,26,10)||starts(68,68,83,32)||starts(79,103,103,83)||
               starts(80,75,3,4)||starts(82,73,70,70)||starts(255,216,255))recognized++ else unknown++
        }catch(_:Exception){errors++}
    }
    override fun toString()="$recognized $unknown $errors"
    companion object {
        fun include(name:String)=!name.startsWith(".")&&!name.equals("eboot.bin",true)&&!name.startsWith("sce_",true)
        fun local(root:File):AssetSample{
            val sample=AssetSample();var dirs=0
            fun scan(dir:File,depth:Int){
                if(depth>3||dirs>=32||sample.full)return
                dirs++
                for(file in dir.listFiles().orEmpty()){
                    if(sample.full)break
                    if(!include(file.name)||Files.isSymbolicLink(file.toPath()))continue
                    if(file.isDirectory)scan(file,depth+1) else if(file.isFile)sample.add{file.inputStream()}
                }
            }
            scan(root,0);return sample
        }
    }
}
