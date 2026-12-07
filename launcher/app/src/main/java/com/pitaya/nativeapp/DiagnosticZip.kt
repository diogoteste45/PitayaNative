package com.pitaya.nativeapp

import java.io.OutputStream
import java.util.zip.ZipEntry
import java.util.zip.ZipOutputStream

/** Export diagnostic text only. No guest dumps, APKs, saves or native libraries. */
object DiagnosticZip {
    private fun frequency(log:String, regex:Regex):String {
        val counts=regex.findAll(log).groupingBy { it.groupValues[1].uppercase(java.util.Locale.ROOT) }.eachCount()
        return if(counts.isEmpty()) "Nenhuma ocorrência registrada. Não prova suporte completo.\n"
        else counts.entries.sortedWith(compareByDescending<Map.Entry<String,Int>>{it.value}.thenBy{it.key})
            .joinToString("\n",postfix="\n"){ "${it.value}\t${it.key}" }
    }
    fun write(output:OutputStream,log:String,device:String,version:String,commit:String,modules:String,hle:String,compatibility:String="",faults:String=""){
        val bounded=log.takeLast(2*1024*1024)
        val gpu=bounded.lineSequence().filter{it.startsWith("[Vulkan] loader=")}.distinct().joinToString("\n")
        val entries=linkedMapOf(
            "engine.log" to bounded,
            "engine-version.txt" to "version=$version\ncommit=$commit\n",
            "loaded-modules.txt" to modules,
            "last-200-hle.txt" to hle,
            "compatibility.txt" to compatibility.ifBlank{"Nenhum relatório estático disponível.\n"},
            "guest-faults.txt" to faults.ifBlank{"Nenhuma falha guest registrada.\n"},
            "performance.txt" to bounded.lineSequence().filter{it.startsWith("[PERF] ")}.joinToString("\n",postfix="\n"),
            "missing-nids.txt" to frequency(bounded,Regex("unimplemented NID (0x[0-9a-fA-F]{8})")),
            "unsupported-instructions.txt" to frequency(bounded,Regex("unsupported at [0-9a-fA-F]+: (\\S+)")),
            "unsupported-usse.txt" to frequency(bounded,Regex("USSE word \\d+ (0x[0-9a-fA-F]{16})")),
            "device-vulkan.txt" to (device+"\n"+gpu.ifBlank{"Nenhuma GPU Vulkan registrada. Execute o teste Vulkan primeiro."}+"\n")
        )
        ZipOutputStream(output).use{zip->
            for((name,value) in entries){zip.putNextEntry(ZipEntry(name));zip.write(value.toByteArray(Charsets.UTF_8));zip.closeEntry()}
        }
    }
}
