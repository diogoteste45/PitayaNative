package com.pitaya.nativeapp
import android.os.Bundle
import com.google.androidgamesdk.GameActivity
class VulkanActivity : GameActivity() {
    private external fun nativeSetSdkMode(mode:Int)
    override fun onCreate(savedInstanceState:Bundle?) {
        nativeSetSdkMode(if(intent.getBooleanExtra("sdkRotation",false)) 6 else if(intent.getBooleanExtra("sdkCube",false)) 5 else if(intent.getBooleanExtra("sdkAudio",false)) 3 else if(intent.getBooleanExtra("sdkTextured",false)) 4 else if(intent.getBooleanExtra("sdkGxm",false)) 2 else if(intent.getBooleanExtra("sdkGuest",false)) 1 else 0)
        super.onCreate(savedInstanceState)
    }
    companion object { init { System.loadLibrary("pitaya_engine");System.loadLibrary("pitaya_android") } }
}
