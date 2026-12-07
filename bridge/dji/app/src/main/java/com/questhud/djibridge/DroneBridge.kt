package com.questhud.djibridge

import android.content.Context
import android.graphics.Bitmap
import android.util.Log
import dji.sdk.keyvalue.key.BatteryKey
import dji.sdk.keyvalue.key.DJIKey
import dji.sdk.keyvalue.key.DJIKeyInfo
import dji.sdk.keyvalue.key.FlightControllerKey
import dji.sdk.keyvalue.key.GimbalKey
import dji.sdk.keyvalue.key.KeyTools
import dji.sdk.keyvalue.key.ProductKey
import dji.sdk.keyvalue.value.common.ComponentIndexType
import dji.v5.common.error.IDJIError
import dji.v5.common.register.DJISDKInitEvent
import dji.v5.manager.KeyManager
import dji.v5.manager.SDKManager
import dji.v5.manager.datacenter.MediaDataCenter
import dji.v5.manager.interfaces.ICameraStreamManager
import dji.v5.manager.interfaces.SDKManagerCallback
import org.json.JSONArray
import org.json.JSONObject
import java.io.ByteArrayOutputStream
import java.net.DatagramPacket
import java.net.DatagramSocket
import java.net.InetAddress
import java.nio.ByteBuffer
import java.util.concurrent.Executors
import java.util.concurrent.TimeUnit
import java.util.concurrent.atomic.AtomicBoolean
import kotlin.math.hypot

/**
 * Reads the aircraft's state and camera through the DJI Mobile SDK and sends
 * them to the HUD over UDP, in the format of src/drone/drone_telemetry.h:
 * one JSON telemetry object per datagram at 10 Hz, and one JPEG per datagram
 * (kept under 60 KB) at [videoFps].
 */
object DroneBridge {
    private const val TAG = "DroneBridge"
    private const val MAX_DATAGRAM = 60_000

    @Volatile var status = "starting SDK"; private set
    @Volatile var registered = false; private set
    @Volatile var connected = false; private set
    @Volatile var sent = 0; private set
    @Volatile var framesSent = 0; private set

    // Where to send; set from the UI.
    @Volatile var target: InetAddress? = null
    @Volatile var port = 47820
    @Volatile var videoFps = 8
    @Volatile var videoWidth = 480

    // Latest aircraft state.
    @Volatile private var productName = "DJI"
    @Volatile private var lat = Double.NaN
    @Volatile private var lon = Double.NaN
    @Volatile private var alt = 0.0
    @Volatile private var yaw = 0.0
    @Volatile private var gimbalPitch = 0.0
    @Volatile private var gimbalYaw = Double.NaN
    @Volatile private var speed = 0.0
    @Volatile private var battery = -1
    @Volatile private var satellites = -1
    @Volatile private var flying = false
    @Volatile private var homeLat = Double.NaN
    @Volatile private var homeLon = Double.NaN

    // Camera field of view for the live view (16:9). Mini 3 / Mini 3 Pro:
    // 82.1 degrees diagonal, which is 74.4 x 46.2 at 16:9.
    @Volatile private var hfov = 74.4
    @Volatile private var vfov = 46.2

    private val socket by lazy { DatagramSocket() }
    private val scheduler = Executors.newSingleThreadScheduledExecutor()
    private val encoder = Executors.newSingleThreadExecutor()
    private val encoding = AtomicBoolean(false)
    private var lastFrameAt = 0L
    private val holder = Any()  // owner of every key listener

    fun init(context: Context) {
        SDKManager.getInstance().init(context, object : SDKManagerCallback {
            override fun onRegisterSuccess() {
                registered = true
                status = "registered, waiting for aircraft"
            }
            override fun onRegisterFailure(error: IDJIError) {
                status = "DJI registration failed: ${error.description()} (check DJI_API_KEY and internet)"
                Log.e(TAG, status)
            }
            override fun onProductDisconnect(productId: Int) {
                connected = false
                status = "aircraft disconnected"
            }
            override fun onProductConnect(productId: Int) {
                connected = true
                status = "aircraft connected"
                startListening()
            }
            override fun onProductChanged(productId: Int) {}
            override fun onInitProcess(event: DJISDKInitEvent, totalProcess: Int) {
                if (event == DJISDKInitEvent.INITIALIZE_COMPLETE) {
                    status = "registering with DJI"
                    SDKManager.getInstance().registerApp()
                }
            }
            override fun onDatabaseDownloadProgress(current: Long, total: Long) {}
            override fun onRemoteServerStateUpdated(state: dji.open.pilot.client.manager.ServerState?) {}
            override fun onRemoteServerCompatibleError(error: IDJIError?) {}
        })
        scheduler.scheduleWithFixedDelay({ sendTelemetry() }, 500, 100, TimeUnit.MILLISECONDS)
    }

    private fun <T> listen(info: DJIKeyInfo<T>, index: ComponentIndexType? = null, onValue: (T) -> Unit) {
        val key: DJIKey<T> = if (index != null) KeyTools.createKey(info, index) else KeyTools.createKey(info)
        KeyManager.getInstance().listen(key, holder, true) { _, value -> if (value != null) onValue(value) }
    }

    private fun startListening() {
        KeyManager.getInstance().cancelListen(holder)
        listen(ProductKey.KeyProductType) { productName = it.name.removePrefix("DJI_").replace('_', ' ') }
        listen(FlightControllerKey.KeyAircraftLocation3D) {
            lat = it.latitude
            lon = it.longitude
            alt = it.altitude  // above the take-off point
        }
        listen(FlightControllerKey.KeyAircraftAttitude) { yaw = (it.yaw + 360) % 360 }
        listen(FlightControllerKey.KeyAircraftVelocity) { speed = hypot(it.x, it.y) }  // north, east
        listen(FlightControllerKey.KeyGPSSatelliteCount) { satellites = it }
        listen(FlightControllerKey.KeyIsFlying) { flying = it }
        listen(FlightControllerKey.KeyHomeLocation) {
            homeLat = it.latitude
            homeLon = it.longitude
        }
        listen(GimbalKey.KeyGimbalAttitude, ComponentIndexType.LEFT_OR_MAIN) {
            gimbalPitch = it.pitch
            gimbalYaw = (it.yaw + 360) % 360
        }
        listen(BatteryKey.KeyChargeRemainingInPercent) { battery = it }

        MediaDataCenter.getInstance().cameraStreamManager.addFrameListener(
            ComponentIndexType.LEFT_OR_MAIN, ICameraStreamManager.FrameFormat.RGBA_8888, frameListener)
    }

    private val frameListener = ICameraStreamManager.CameraFrameListener { data, offset, length, width, height, _ ->
        val now = System.currentTimeMillis()
        if (target == null || now - lastFrameAt < 1000L / videoFps.coerceAtLeast(1)) return@CameraFrameListener
        if (!encoding.compareAndSet(false, true)) return@CameraFrameListener  // still encoding the last one
        lastFrameAt = now
        val copy = data.copyOfRange(offset, offset + length)
        encoder.execute {
            try {
                sendFrame(copy, width, height)
            } finally {
                encoding.set(false)
            }
        }
    }

    private fun sendFrame(rgba: ByteArray, width: Int, height: Int) {
        val full = Bitmap.createBitmap(width, height, Bitmap.Config.ARGB_8888)
        full.copyPixelsFromBuffer(ByteBuffer.wrap(rgba))
        val w = videoWidth.coerceAtMost(width)
        val small = Bitmap.createScaledBitmap(full, w, w * height / width, true)
        full.recycle()
        var quality = 60
        var jpeg: ByteArray
        do {
            val out = ByteArrayOutputStream()
            small.compress(Bitmap.CompressFormat.JPEG, quality, out)
            jpeg = out.toByteArray()
            quality -= 15
        } while (jpeg.size > MAX_DATAGRAM && quality > 10)
        small.recycle()
        if (jpeg.size <= MAX_DATAGRAM && send(jpeg)) framesSent++
    }

    private fun sendTelemetry() {
        if (!connected || lat.isNaN() || lon.isNaN() || (lat == 0.0 && lon == 0.0)) return
        val j = JSONObject()
            .put("t", "tel")
            .put("name", productName)
            .put("lat", lat).put("lon", lon).put("alt", alt)
            .put("hdg", yaw)
            .put("gp", gimbalPitch)
            .put("gy", if (gimbalYaw.isNaN()) yaw else gimbalYaw)
            .put("hfov", hfov).put("vfov", vfov)
            .put("spd", speed)
            .put("bat", battery)
            .put("sats", satellites)
            .put("fly", flying)
        if (!homeLat.isNaN() && !(homeLat == 0.0 && homeLon == 0.0)) j.put("home", JSONArray().put(homeLat).put(homeLon))
        if (send(j.toString().toByteArray())) sent++
    }

    private fun send(bytes: ByteArray): Boolean {
        val to = target ?: return false
        return try {
            socket.send(DatagramPacket(bytes, bytes.size, to, port))
            true
        } catch (e: Exception) {
            status = "send failed: ${e.message}"
            false
        }
    }

    fun describe(): String = buildString {
        appendLine(status)
        if (connected) {
            appendLine("$productName  ${"%.6f".format(lat)}, ${"%.6f".format(lon)}  ${"%.0f".format(alt)} m")
            appendLine("heading ${"%.0f".format(yaw)}  gimbal ${"%.0f".format(gimbalPitch)} / ${"%.0f".format(gimbalYaw)}  battery $battery%  sats $satellites")
        }
        append("to ${target?.hostAddress ?: "(no HUD address)"}:$port  telemetry $sent  frames $framesSent")
    }
}
