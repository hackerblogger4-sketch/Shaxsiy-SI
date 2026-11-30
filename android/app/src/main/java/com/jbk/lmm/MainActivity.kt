package com.jbk.lmm

import android.app.Activity
import android.content.Intent
import android.net.Uri
import android.os.Bundle
import android.os.ParcelFileDescriptor
import android.view.Gravity
import android.view.ViewGroup
import android.widget.Button
import android.widget.EditText
import android.widget.LinearLayout
import android.widget.ScrollView
import android.widget.TextView
import java.util.concurrent.Executors

class MainActivity : Activity() {
    private val worker = Executors.newSingleThreadExecutor()
    private var modelDescriptor: ParcelFileDescriptor? = null
    private lateinit var statusView: TextView
    private lateinit var input: EditText
    private lateinit var answerView: TextView

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)

        statusView = TextView(this).apply {
            text = "Model tanlanmagan: $MODEL_FILE"
            textSize = 14f
        }
        input = EditText(this).apply {
            hint = "Savolingizni yozing…"
            minLines = 2
            maxLines = 5
        }
        answerView = TextView(this).apply {
            text = "JBK LMM — Qwen2.5 3B Instruct (Q4_K_M)"
            textSize = 16f
            setTextIsSelectable(true)
        }

        val chooseButton = Button(this).apply {
            text = "GGUF modelni tanlash"
            setOnClickListener { chooseModel() }
        }
        val sendButton = Button(this).apply {
            text = "Yuborish"
            setOnClickListener { sendPrompt() }
        }

        val content = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setPadding(24, 24, 24, 24)
            addView(TextView(this@MainActivity).apply {
                text = "JBK LMM 4.7"
                textSize = 25f
                gravity = Gravity.CENTER
            })
            addView(statusView)
            addView(chooseButton)
            addView(input)
            addView(sendButton)
            addView(answerView, ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT)
        }
        setContentView(ScrollView(this).apply { addView(content) })
    }

    private fun chooseModel() {
        val intent = Intent(Intent.ACTION_OPEN_DOCUMENT).apply {
            addCategory(Intent.CATEGORY_OPENABLE)
            type = "*/*"
            addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION or Intent.FLAG_GRANT_PERSISTABLE_URI_PERMISSION)
        }
        startActivityForResult(intent, REQUEST_MODEL)
    }

    @Deprecated("Using the platform document picker for broad Android compatibility")
    override fun onActivityResult(requestCode: Int, resultCode: Int, data: Intent?) {
        super.onActivityResult(requestCode, resultCode, data)
        if (requestCode != REQUEST_MODEL || resultCode != RESULT_OK) return
        val uri: Uri = data?.data ?: return
        try {
            contentResolver.takePersistableUriPermission(uri, Intent.FLAG_GRANT_READ_URI_PERMISSION)
        } catch (_: SecurityException) {
            // The opened descriptor remains valid for this activity session.
        }

        val newDescriptor = contentResolver.openFileDescriptor(uri, "r")
        if (newDescriptor == null) {
            statusView.text = "Model faylini ochib bo‘lmadi."
            return
        }
        modelDescriptor?.close()
        modelDescriptor = newDescriptor
        statusView.text = "Model yuklanmoqda…"
        worker.execute {
            val result = NativeBridge.nativeLoadModelFd(newDescriptor.fd)
            runOnUiThread { statusView.text = result }
        }
    }

    private fun sendPrompt() {
        val prompt = input.text.toString().trim()
        if (prompt.isEmpty()) return
        answerView.text = "Javob tayyorlanmoqda…"
        worker.execute {
            val result = NativeBridge.nativeGenerate(prompt)
            runOnUiThread { answerView.text = result }
        }
    }

    override fun onDestroy() {
        worker.execute { NativeBridge.nativeUnload() }
        worker.shutdown()
        modelDescriptor?.close()
        modelDescriptor = null
        super.onDestroy()
    }

    companion object {
        private const val REQUEST_MODEL = 4701
        private const val MODEL_FILE = "qwen2.5-3b-instruct-q4_k_m.gguf"
    }
}

private object NativeBridge {
    init { System.loadLibrary("jbklmm") }
    external fun status(): String
    external fun nativeLoadModelFd(fd: Int): String
    external fun nativeGenerate(prompt: String): String
    external fun nativeUnload()
}
