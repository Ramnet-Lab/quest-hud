plugins {
    id("com.android.application")
    id("org.jetbrains.kotlin.android")
}

val djiSdkVersion = "5.21.0"
val djiApiKey: String = (findProperty("DJI_API_KEY") as String?) ?: System.getenv("DJI_API_KEY") ?: ""

android {
    namespace = "com.questhud.djibridge"
    compileSdk = 35

    defaultConfig {
        applicationId = "com.questhud.djibridge"
        minSdk = 24
        targetSdk = 34
        versionCode = 1
        versionName = "0.1"
        manifestPlaceholders["djiApiKey"] = djiApiKey
        ndk { abiFilters += "arm64-v8a" }
    }

    buildTypes {
        release {
            isMinifyEnabled = false
        }
    }
    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }
    kotlinOptions { jvmTarget = "17" }

    // The DJI SDK ships native libraries that must stay uncompressed and
    // unstripped, and some appear in more than one of its artifacts.
    packaging {
        jniLibs {
            useLegacyPackaging = true
            keepDebugSymbols += "*/*/libconstants.so"
            keepDebugSymbols += "*/*/libdji_innertools.so"
            keepDebugSymbols += "*/*/libdjibase.so"
            keepDebugSymbols += "*/*/libDJICSDKCommon.so"
            keepDebugSymbols += "*/*/libDJIFlySafeCore-CSDK.so"
            keepDebugSymbols += "*/*/libdjifs_jni-CSDK.so"
            keepDebugSymbols += "*/*/libDJIRegister.so"
            keepDebugSymbols += "*/*/libdjisdk_jni.so"
            keepDebugSymbols += "*/*/libDJIUpgradeCore.so"
            keepDebugSymbols += "*/*/libDJIUpgradeJNI.so"
            keepDebugSymbols += "*/*/libDJIWaypointV2Core-CSDK.so"
            keepDebugSymbols += "*/*/libdjiwpv2-CSDK.so"
            keepDebugSymbols += "*/*/libFlightRecordEngine.so"
            keepDebugSymbols += "*/*/libvideo-framing.so"
            keepDebugSymbols += "*/*/libwaes.so"
            keepDebugSymbols += "*/*/libagora-rtsa-sdk.so"
            keepDebugSymbols += "*/*/libc++.so"
            keepDebugSymbols += "*/*/libc++_shared.so"
            keepDebugSymbols += "*/*/libmrtc_28181.so"
            keepDebugSymbols += "*/*/libmrtc_agora.so"
            keepDebugSymbols += "*/*/libmrtc_core.so"
            keepDebugSymbols += "*/*/libmrtc_core_jni.so"
            keepDebugSymbols += "*/*/libmrtc_data.so"
            keepDebugSymbols += "*/*/libmrtc_log.so"
            keepDebugSymbols += "*/*/libmrtc_onvif.so"
            keepDebugSymbols += "*/*/libmrtc_rtmp.so"
            keepDebugSymbols += "*/*/libmrtc_rtsp.so"
            pickFirsts += "lib/*/libc++_shared.so"
        }
        resources {
            excludes += "META-INF/rxjava.properties"
        }
    }
}

dependencies {
    implementation("com.dji:dji-sdk-v5-aircraft:$djiSdkVersion")
    compileOnly("com.dji:dji-sdk-v5-aircraft-provided:$djiSdkVersion")
    runtimeOnly("com.dji:dji-sdk-v5-networkImp:$djiSdkVersion")
}
