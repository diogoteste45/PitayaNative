package com.pitaya.nativeapp
import com.google.androidgamesdk.GameActivity
class VulkanActivity : GameActivity() {
    companion object { init { System.loadLibrary("pitaya_android") } }
}
