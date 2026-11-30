package com.github.vertesan.solis_patch.config

import java.net.URI
import java.util.Locale

object CustomServer {
    const val KEY = "customServerOrigin"

    /** An empty value disables the custom server. A host without a scheme defaults to HTTPS. */
    fun origin(input: String): String? {
        val text = input.trim()
        if (text.isEmpty()) return ""
        if (text.length > 280) return null
        val uri = runCatching { URI(if ("://" in text) text else "https://$text") }.getOrNull() ?: return null
        val host = uri.host ?: return null
        if (!uri.scheme.equals("https", ignoreCase = true) || uri.rawUserInfo != null ||
            uri.rawQuery != null || uri.rawFragment != null || uri.rawPath !in listOf("", "/") ||
            uri.rawAuthority.endsWith(':') || '%' in host || (uri.port != -1 && uri.port !in 1..65535)) return null
        return "https://" + host.lowercase(Locale.ROOT) + if (uri.port == -1 || uri.port == 443) "" else ":${uri.port}"
    }
}
