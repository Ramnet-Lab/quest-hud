package com.questhud.djibridge

import android.app.Application
import android.content.Context

class BridgeApplication : Application() {
    override fun attachBaseContext(base: Context) {
        super.attachBaseContext(base)
        // Required by the DJI SDK before anything else touches it.
        com.cySdkyc.clx.Helper.install(this)
    }

    override fun onCreate() {
        super.onCreate()
        DroneBridge.init(this)
    }
}
