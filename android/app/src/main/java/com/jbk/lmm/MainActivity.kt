package com.jbk.lmm

import android.app.Activity
import android.os.Bundle
import android.view.Gravity
import android.widget.LinearLayout
import android.widget.TextView

class MainActivity : Activity() {
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        val title = TextView(this).apply {
            text = "JBK LMM 4.7"
            textSize = 26f
            gravity = Gravity.CENTER
        }
        val status = TextView(this).apply {
            text = "Android shell is running.\n" + NativeBridge.status()
            textSize = 16f
            gravity = Gravity.CENTER
        }
        val layout = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            gravity = Gravity.CENTER
            setPadding(28, 28, 28, 28)
            addView(title)
            addView(status)
        }
        setContentView(layout)
    }
}
private object NativeBridge {
    init { System.loadLibrary("jbklmm") }
    external fun status(): String
}
