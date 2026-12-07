package com.pitaya.nativeapp
import android.os.Bundle
import android.view.MotionEvent
import android.view.KeyEvent
import com.google.androidgamesdk.GameActivity
class VulkanActivity : GameActivity() {
    private external fun nativeSetSdkMode(mode:Int)
    private external fun nativeSetSdkInput(bits:Int)
    private external fun nativeSetDriverPath(path:String)
    private var inputMode=false
    private var pressed=false
    private var touchBits=0
    private fun sendInput(){nativeSetSdkInput((if(pressed)1 else 0) or touchBits)}
    override fun dispatchTouchEvent(event:MotionEvent):Boolean {
        if(!inputMode)return super.dispatchTouchEvent(event)
        when(event.actionMasked){
            MotionEvent.ACTION_DOWN,MotionEvent.ACTION_MOVE -> {
                val w=window.decorView.width.coerceAtLeast(1); val h=window.decorView.height.coerceAtLeast(1)
                val x=(event.x/w*1919).toInt().coerceIn(0,1919); val y=(event.y/h*1087).toInt().coerceIn(0,1087)
                touchBits=2 or (x shl 2) or (y shl 13);sendInput()
            }
            MotionEvent.ACTION_UP,MotionEvent.ACTION_CANCEL -> {touchBits=0;sendInput()}
        }
        return true
    }
    override fun dispatchKeyEvent(event:KeyEvent):Boolean {
        if(inputMode&&event.keyCode==KeyEvent.KEYCODE_BUTTON_A){pressed=event.action==KeyEvent.ACTION_DOWN;sendInput();return true}
        return super.dispatchKeyEvent(event)
    }
    override fun onPause(){if(inputMode){pressed=false;touchBits=0;sendInput()};super.onPause()}
    override fun onCreate(savedInstanceState:Bundle?) {
        inputMode=intent.getBooleanExtra("sdkInput",false)
        val pvrtc=intent.getIntExtra("sdkPvrtc",0)
        nativeSetSdkMode(if(intent.getBooleanExtra("sdkFsrGxm",false)) 11 else if(intent.getBooleanExtra("sdkFsr",false)) 10 else if(pvrtc==2) 8 else if(pvrtc==4) 9 else if(inputMode) 7 else if(intent.getBooleanExtra("sdkRotation",false)) 6 else if(intent.getBooleanExtra("sdkCube",false)) 5 else if(intent.getBooleanExtra("sdkAudio",false)) 3 else if(intent.getBooleanExtra("sdkTextured",false)) 4 else if(intent.getBooleanExtra("sdkGxm",false)) 2 else if(intent.getBooleanExtra("sdkGuest",false)) 1 else 0)
        val prefs=getSharedPreferences("pitaya_ui",MODE_PRIVATE)
        val selected=if(intent.getBooleanExtra("invalidDriverTest",false)) java.io.File(filesDir,"invalid-driver.so").absolutePath else if(prefs.getBoolean("custom_driver",false)) java.io.File(filesDir,"drivers/selected.so").absolutePath else ""
        nativeSetDriverPath(selected)
        super.onCreate(savedInstanceState)
    }
    companion object { init { System.loadLibrary("pitaya_engine");System.loadLibrary("pitaya_android") } }
}
