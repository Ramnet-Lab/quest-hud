package com.questhud.djibridge

import android.Manifest
import android.app.Activity
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.text.InputType
import android.widget.Button
import android.widget.EditText
import android.widget.LinearLayout
import android.widget.TextView
import java.net.InetAddress
import kotlin.concurrent.thread

/** One screen: the HUD's address, a start button, and what the bridge is doing. */
class MainActivity : Activity() {
    private val handler = Handler(Looper.getMainLooper())
    private lateinit var statusView: TextView

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        requestPermissions(arrayOf(Manifest.permission.ACCESS_FINE_LOCATION, Manifest.permission.ACCESS_COARSE_LOCATION), 1)
        val prefs = getSharedPreferences("bridge", MODE_PRIVATE)

        val host = EditText(this).apply {
            hint = "HUD address (Quest IP)"
            setText(prefs.getString("host", ""))
            inputType = InputType.TYPE_CLASS_TEXT
        }
        val port = EditText(this).apply {
            hint = "port"
            setText(prefs.getInt("port", 47820).toString())
            inputType = InputType.TYPE_CLASS_NUMBER
        }
        val start = Button(this).apply { text = "Send to HUD" }
        statusView = TextView(this).apply { textSize = 16f }

        start.setOnClickListener {
            val h = host.text.toString().trim()
            val p = port.text.toString().toIntOrNull() ?: 47820
            prefs.edit().putString("host", h).putInt("port", p).apply()
            thread {  // name lookup is network I/O
                DroneBridge.target = runCatching { InetAddress.getByName(h) }.getOrNull()
                DroneBridge.port = p
            }
        }

        setContentView(LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setPadding(32, 32, 32, 32)
            addView(host)
            addView(port)
            addView(start)
            addView(statusView)
        })
    }

    override fun onResume() {
        super.onResume()
        handler.post(object : Runnable {
            override fun run() {
                statusView.text = DroneBridge.describe()
                handler.postDelayed(this, 500)
            }
        })
    }

    override fun onPause() {
        super.onPause()
        handler.removeCallbacksAndMessages(null)
    }
}
