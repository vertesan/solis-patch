package com.github.vertesan.solis_patch

import android.content.Intent
import android.content.res.Configuration
import android.os.Bundle
import android.util.Log
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import androidx.lifecycle.ViewModelProvider
import com.github.vertesan.solis_patch.config.Appearance
import com.github.vertesan.solis_patch.config.AppLanguage
import com.github.vertesan.solis_patch.config.ConfigStore
import com.github.vertesan.solis_patch.ui.CompanionScreen
import com.github.vertesan.solis_patch.ui.CompanionSettings
import com.github.vertesan.solis_patch.ui.LocalizedContent

class MainActivity : ComponentActivity() {
    private val settings by lazy { ViewModelProvider(this)[CompanionSettings::class.java] }
    private var language by mutableStateOf(AppLanguage.SYSTEM)

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        language = Appearance.language(this)
        try {
            grantUriPermission(BuildConfig.TARGET_APP, ConfigStore.URI, Intent.FLAG_GRANT_READ_URI_PERMISSION)
        } catch (error: SecurityException) {
            Log.w(BuildConfig.LOG_TAG, "Could not grant the settings URI", error)
        }
        setContent {
            LocalizedContent(this, language) {
                CompanionScreen(this, settings, language) { selected ->
                    Appearance.setLanguage(this, selected)
                    language = selected
                }
            }
        }
    }

    override fun onConfigurationChanged(newConfig: Configuration) {
        super.onConfigurationChanged(newConfig)
        language = Appearance.language(this)
    }

    override fun onResume() {
        super.onResume()
        language = Appearance.language(this)
    }

    override fun onStop() {
        settings.flush()
        super.onStop()
    }
}
