package com.pitaya.nativeapp
import android.app.Activity
import android.os.Bundle
import android.widget.TextView
class MainActivity : Activity() {
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        setContentView(TextView(this).apply {
            text = "Pitaya Native\nDevelopment build — game execution not available"
            textSize = 22f
            setPadding(32, 64, 32, 32)
        })
    }
}
