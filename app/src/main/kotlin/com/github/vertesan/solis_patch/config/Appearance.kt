package com.github.vertesan.solis_patch.config

import android.app.Activity
import android.app.LocaleManager
import android.content.Context
import android.content.res.Configuration
import android.os.Build
import android.os.LocaleList
import androidx.annotation.StringRes
import com.github.vertesan.solis_patch.R
import java.util.Locale

enum class AppLanguage(val tag: String, @StringRes val label: Int) {
    SYSTEM("", R.string.language_system),
    ENGLISH("en", R.string.language_english),
    CHINESE("zh-Hans", R.string.language_chinese),
    JAPANESE("ja", R.string.language_japanese),
    KOREAN("ko-KR", R.string.language_korean);

    companion object {
        fun match(locales: LocaleList): AppLanguage {
            for (i in 0 until locales.size()) {
                when (locales[i].language) {
                    "en" -> return ENGLISH
                    "zh" -> return CHINESE
                    "ja" -> return JAPANESE
                    "ko" -> return KOREAN
                }
            }
            return ENGLISH
        }
    }
}

enum class AppTheme(@StringRes val label: Int) {
    SYSTEM(R.string.theme_system), LIGHT(R.string.theme_light), DARK(R.string.theme_dark)
}

/** Companion-only preferences. The game receives localized display text through SettingsProvider. */
object Appearance {
    private fun prefs(context: Context) = context.getSharedPreferences("appearance", Context.MODE_PRIVATE)

    fun language(context: Context): AppLanguage {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
            val locales = context.getSystemService(LocaleManager::class.java).applicationLocales
            return if (locales.isEmpty) AppLanguage.SYSTEM else AppLanguage.match(locales)
        }
        val tag = prefs(context).getString("language", "")
        return AppLanguage.entries.firstOrNull { it.tag == tag } ?: AppLanguage.SYSTEM
    }

    fun setLanguage(activity: Activity, language: AppLanguage) {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
            val manager = activity.getSystemService(LocaleManager::class.java)
            val requested = LocaleList.forLanguageTags(language.tag)
            if (manager.applicationLocales != requested) manager.applicationLocales = requested
        } else if (language != this.language(activity)) {
            prefs(activity).edit().putString("language", language.tag).apply()
        }
    }

    fun theme(context: Context): AppTheme {
        val name = prefs(context).getString("theme", null)
        return AppTheme.entries.firstOrNull { it.name == name } ?: AppTheme.SYSTEM
    }

    fun setTheme(context: Context, theme: AppTheme) {
        prefs(context).edit().putString("theme", theme.name).apply()
    }

    fun locale(context: Context, choice: AppLanguage): Locale {
        val systemLocales = if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU)
            context.getSystemService(LocaleManager::class.java).systemLocales
        else android.content.res.Resources.getSystem().configuration.locales
        val language = if (choice == AppLanguage.SYSTEM) AppLanguage.match(systemLocales) else choice
        return Locale.forLanguageTag(language.tag)
    }

    fun localized(context: Context): Context {
        val configuration = Configuration().apply {
            fontScale = 0f // Inherit the device's text size when applying the locale-only override.
            setLocale(locale(context, language(context)))
        }
        return context.createConfigurationContext(configuration)
    }
}
