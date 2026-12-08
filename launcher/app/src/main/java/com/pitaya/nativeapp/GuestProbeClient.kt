package com.pitaya.nativeapp

import android.content.*
import android.os.*
import android.util.AtomicFile
import java.io.File
import java.util.concurrent.CountDownLatch
import java.util.concurrent.TimeUnit
import java.util.concurrent.atomic.AtomicReference

object GuestProbeClient {
    const val DONE=10
    const val FAILED=11
    data class Result(val outcome:String,val report:String)
    private val snapshotPattern=Regex("status=-5 thread=1 pc=0x[0-9a-f]+ library=0x[0-9a-f]+ nid=0x[0-9a-f]+ flags=0x[0-9a-f]+ r0=0x[0-9a-f]+ r1=0x[0-9a-f]+ r2=0x[0-9a-f]+ r3=0x[0-9a-f]+ r4=0x[0-9a-f]+ r5=0x[0-9a-f]+ r6=0x[0-9a-f]+ r7=0x[0-9a-f]+ r8=0x[0-9a-f]+ r9=0x[0-9a-f]+ r10=0x[0-9a-f]+ r11=0x[0-9a-f]+ r12=0x[0-9a-f]+ sp=0x[0-9a-f]+ lr=0x[0-9a-f]+")
    internal fun validSnapshot(value:String)=value.length<=512 && snapshotPattern.matches(value)
    internal fun writeFile(file:File,text:String){
        val atomic=AtomicFile(file);val out=atomic.startWrite()
        try{out.write(text.toByteArray(Charsets.UTF_8));atomic.finishWrite(out)}catch(e:Exception){atomic.failWrite(out);throw e}
    }
    private fun readFile(file:File)=runCatching{AtomicFile(file).openRead().use{input->
        val data=ByteArray(2049);var count=0
        while(count<data.size){val n=input.read(data,count,data.size-count);if(n<=0)break;count+=n}
        if(count>2048)"" else String(data,0,count,Charsets.UTF_8)
    }}.getOrDefault("")
    fun lastReport(context:Context)=readFile(File(context.filesDir,"isolated-probe-result.txt"))
    /** Blocking, only on background or instrumentation thread. No user-supplied payload. */
    @Synchronized fun run(context:Context,terminate:Boolean):Result{
        check(Looper.myLooper()!=Looper.getMainLooper())
        val app=context.applicationContext
        val state=File(app.filesDir,"isolated-probe-state.txt")
        AtomicFile(state).delete()
        val latch=CountDownLatch(1)
        val outcome=AtomicReference<String?>(null)
        val failure=AtomicReference<String?>(null)
        fun complete(value:String){if(outcome.compareAndSet(null,value))latch.countDown()}
        val receiver=Messenger(Handler(Looper.getMainLooper()){m->
            if(m.what==DONE)complete("finished") else if(m.what==FAILED){failure.set(m.data.getString("reason")?.takeIf{it in setOf("native_empty","schema_mismatch","checkpoint_write_failed")} ?: "service_failed");complete("failed")}
            true
        })
        val connection=object:ServiceConnection{
            override fun onServiceConnected(name:ComponentName,binder:IBinder){
                if(outcome.get()!=null)return
                try{Messenger(binder).send(Message.obtain(null,if(terminate)2 else 1).apply{replyTo=receiver})}
                catch(_:RemoteException){complete("process_died")}
            }
            override fun onServiceDisconnected(name:ComponentName){complete("process_died")}
            override fun onBindingDied(name:ComponentName){complete("process_died")}
            override fun onNullBinding(name:ComponentName){complete("failed")}
        }
        var bound=false
        try{
            bound=app.bindService(Intent(app,GuestProbeService::class.java),connection,Context.BIND_AUTO_CREATE)
            if(!bound)complete("failed")
            if(!latch.await(10,TimeUnit.SECONDS))complete("timeout")
        }finally{if(bound)app.unbindService(connection)}
        val checkpoint=readFile(state)
        val lines=checkpoint.trim().lines()
        val pid=lines.firstOrNull()?.removePrefix("probe_pid=")?.toIntOrNull()
        val valid=lines.size==3 && pid!=null && pid>0 && pid!=Process.myPid() &&
            lines[1]=="checkpoint=guest_watchdog_return" && validSnapshot(lines[2])
        val result=outcome.get() ?: "failed"
        // A process death alone is not evidence that the requested probe reached its checkpoint.
        val verified=if(result in listOf("finished","process_died")&&!valid)"failed" else result
        val report="outcome=$verified\nmode=${if(terminate)"native_sigkill" else "watchdog"}\nlauncher_pid=${Process.myPid()}\nraw_outcome=$result\n"+(failure.get()?.let{"failure_reason=$it\n"}?:"")+(if(valid)checkpoint else "checkpoint=unavailable\n")
        writeFile(File(app.filesDir,"isolated-probe-result.txt"),report)
        return Result(verified,report)
    }
}
