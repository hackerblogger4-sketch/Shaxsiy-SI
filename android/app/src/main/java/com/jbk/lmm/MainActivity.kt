package com.jbk.lmm

import android.app.Activity
import android.content.Intent
import android.net.Uri
import android.os.Bundle
import android.view.Gravity
import android.view.ViewGroup
import android.widget.Button
import android.widget.EditText
import android.widget.LinearLayout
import android.widget.ScrollView
import android.widget.TextView
import java.io.File
import java.util.concurrent.Executors

class MainActivity : Activity() {
    private val worker = Executors.newSingleThreadExecutor()
    private lateinit var statusView: TextView
    private lateinit var input: EditText
    private lateinit var answerView: TextView
    @Volatile private var modelReady = false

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
            text = "JBK LMM — Qwen2.5-3B-Instruct Q4_K_M"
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

        val layout = LinearLayout(this).apply {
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
        setContentView(ScrollView(this).apply { addView(layout) })

        val savedModel = File(filesDir, MODEL_FILE)
        if (savedModel.isFile && savedModel.length() > 0L) {
            statusView.text = "Oldin tanlangan Qwen GGUF yuklanmoqda…"
            worker.execute {
                val result = NativeBridge.nativeLoadModel(savedModel.absolutePath)
                modelReady = result.startsWith("Qwen2.5")
                runOnUiThread { statusView.text = result }
            }
        }
    }

    private fun chooseModel() {
        val intent = Intent(Intent.ACTION_OPEN_DOCUMENT).apply {
            addCategory(Intent.CATEGORY_OPENABLE)
            type = "*/*"
            addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION or Intent.FLAG_GRANT_PERSISTABLE_URI_PERMISSION)
        }
        startActivityForResult(intent, REQUEST_MODEL)
    }

    @Deprecated("Platform document picker for broad Android compatibility")
    override fun onActivityResult(requestCode: Int, resultCode: Int, data: Intent?) {
        super.onActivityResult(requestCode, resultCode, data)
        if (requestCode != REQUEST_MODEL || resultCode != RESULT_OK) return
        val uri: Uri = data?.data ?: return
        statusView.text = "Model ichki xotiraga ko‘chirilmoqda…"
        modelReady = false

        worker.execute {
            try {
                val target = File(filesDir, MODEL_FILE)
                contentResolver.openInputStream(uri)?.use { source ->
                    target.outputStream().use { destination -> source.copyTo(destination) }
                } ?: throw IllegalStateException("Tanlangan faylni o‘qib bo‘lmadi.")
                val result = NativeBridge.nativeLoadModel(target.absolutePath)
                modelReady = result.startsWith("Qwen2.5")
                runOnUiThread { statusView.text = result }
            } catch (e: Exception) {
                runOnUiThread { statusView.text = "Model yuklash xatosi: ${e.message}" }
            }
        }
    }

    private fun sendPrompt() {
        val prompt = input.text.toString().trim()
        if (prompt.isEmpty()) return
        if (!modelReady) {
            answerView.text = "Avval GGUF modelini tanlang."
            return
        }
        answerView.text = "Javob tayyorlanmoqda…"
        worker.execute {
            val result = NativeBridge.nativeGenerate(prompt)
            runOnUiThread { answerView.text = result }
        }
    }

    override fun onDestroy() {
        worker.execute { NativeBridge.nativeUnload() }
        worker.shutdown()
        super.onDestroy()
    }

    companion object {
        private const val REQUEST_MODEL = 4701
        private const val MODEL_FILE = "qwen2.5-3b-instruct-q4_k_m.gguf"
    }
}

private object NativeBridge {
    init { System.loadLibrary("jbklmm") }
    external fun nativeLoadModel(path: String): String
    external fun nativeGenerate(prompt: String): String
    external fun nativeUnload()
}
