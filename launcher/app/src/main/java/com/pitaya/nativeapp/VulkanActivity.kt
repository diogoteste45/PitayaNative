package com.pitaya.nativeapp
import android.os.Bundle
import com.google.androidgamesdk.GameActivity
class VulkanActivity : GameActivity() {
    private external fun nativeSetSdkMode(enabled:Boolean)
    override fun onCreate(savedInstanceState:Bundle?) {
        nativeSetSdkMode(intent.getBooleanExtra("sdkGuest",false))
        super.onCreate(savedInstanceState)
    }
    companion object { init { System.loadLibrary("pitaya_engine");System.loadLibrary("pitaya_android") } }
}
