package com.github.vertesan.solis_patch.runtime

import android.annotation.SuppressLint
import android.util.Log
import com.github.vertesan.solis_patch.BuildConfig
import com.github.vertesan.solis_patch.SolisModule
import java.net.HttpURLConnection
import java.net.MalformedURLException
import java.net.Proxy
import java.net.URL
import java.util.concurrent.atomic.AtomicBoolean

internal fun versionedGoogleServiceUrl(source: URL, rewrite: (String) -> String?): URL? {
    if (!source.protocol.equals("https", ignoreCase = true) || source.userInfo != null) return null
    val spec = rewrite(source.toExternalForm()) ?: return null
    // The context constructor preserves a per-URL stream handler. A handler may
    // parse differently, so forward only an exact change to the raw path.
    val result = try {
        URL(source, spec)
    } catch (_: MalformedURLException) {
        return null
    }
    return result
}

internal fun SolisModule.hookServiceConnections() {
    val reported = AtomicBoolean()
    fun route(source: URL): URL? {
        val url = versionedGoogleServiceUrl(source, SolisModule::nativeVersionedServiceUrl) ?: return null
        if (reported.compareAndSet(false, true)) Log.d(BuildConfig.LOG_TAG, "Replaced an Android service request")
        return url
    }

    fun install(platformFactory: Boolean, register: () -> Unit) {
        val installed = try {
            register()
            true
        } catch (_: ReflectiveOperationException) {
            false
        } catch (_: LinkageError) {
            false
        } catch (_: RuntimeException) {
            false
        }
        SolisModule.nativeReportServiceUrlHook(platformFactory, installed)
    }

    install(platformFactory = false) {
        // All five in-game Google SDK services use the zero-argument overload on 6.1.1.
        hook(URL::class.java.getDeclaredMethod("openConnection")).intercept { chain ->
            val url = route(chain.thisObject as URL)
            if (url == null) chain.proceed() else chain.proceedWith(url)
        }
    }
    install(platformFactory = true) {
        // ART can inline URL.openConnection(). Android's default HTTPS handler
        // still uses this factory to construct the connection, with the chosen proxy.
        val factory = Class.forName("com.android.okhttp.OkUrlFactory", false, URL::class.java.classLoader)
        // Optional Vector hook in the game process. Some platform builds hide this
        // method; install() reports that independently of the public URL hook.
        @SuppressLint("BlockedPrivateApi")
        val open = factory.getDeclaredMethod("open", URL::class.java, Proxy::class.java)
        if (open.returnType != HttpURLConnection::class.java) throw NoSuchMethodException("OkUrlFactory.open")
        hook(open).intercept { chain ->
            val url = (chain.getArg(0) as? URL)?.let(::route)
            if (url == null) chain.proceed() else chain.proceed(arrayOf(url, chain.getArg(1)))
        }
    }
}
