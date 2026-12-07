package com.pitaya.nativeapp

import android.app.Service
import android.content.Intent
import android.os.*
import android.util.AtomicFile
import java.io.File
import java.util.concurrent.Executors
import java.util.concurrent.atomic.AtomicBoolean

/** Only the bundled original probe may run here. Separate process, same app UID. */
class GuestProbeService : Service() {
    private external fun nativeProbe():String
    private external fun nativeTerminateProbe()
    private val worker=Executors.newSingleThreadExecutor()
    private val started=AtomicBoolean(false)
    private val main=Handler(Looper.getMainLooper())
    private val deadline=Runnable { Process.killProcess(Process.myPid()) }
    private val endpoint=Messenger(Handler(Looper.getMainLooper()){msg->
        val reply=msg.replyTo
        if(msg.what !in 1..2 || reply==null || !started.compareAndSet(false,true)) return@Handler true
        val terminate=msg.what==2
        main.postDelayed(deadline,5000)
        worker.execute {
            try {
                val snapshot=nativeProbe().trim().lines().lastOrNull().orEmpty()
                // Only the controlled numeric register/NID snapshot can leave the process.
                if(!GuestProbeClient.validSnapshot(snapshot)) {
                    reply.send(Message.obtain(null,GuestProbeClient.FAILED))
                }else{
                    GuestProbeClient.writeFile(File(filesDir,"isolated-probe-state.txt"),
                        "probe_pid=${Process.myPid()}\ncheckpoint=guest_watchdog_return\n$snapshot\n")
                    if(terminate) nativeTerminateProbe()
                    else reply.send(Message.obtain(null,GuestProbeClient.DONE))
                }
            }catch(_:Exception){runCatching{reply.send(Message.obtain(null,GuestProbeClient.FAILED))}}
            finally {main.removeCallbacks(deadline)}
        }
        true
    })
    override fun onBind(intent:Intent):IBinder=endpoint.binder
    override fun onDestroy(){worker.shutdownNow();super.onDestroy()}
    companion object {init{System.loadLibrary("pitaya_engine")}}
}
