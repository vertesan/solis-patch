package com.github.vertesan.solis_patch.ui

import android.app.Activity
import android.content.res.Configuration
import android.view.ContextThemeWrapper
import android.view.View
import androidx.compose.runtime.Composable
import androidx.compose.runtime.CompositionLocalProvider
import androidx.compose.runtime.remember
import androidx.compose.ui.platform.LocalConfiguration
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.platform.LocalLayoutDirection
import androidx.compose.ui.platform.LocalResources
import androidx.compose.ui.unit.LayoutDirection
import com.github.vertesan.solis_patch.config.AppLanguage
import com.github.vertesan.solis_patch.config.Appearance

/** Update resources inside the existing window, including dialogs and number formatting. */
@Composable
fun LocalizedContent(activity: Activity, choice: AppLanguage, content: @Composable () -> Unit) {
    val systemConfiguration = LocalConfiguration.current
    val locale = Appearance.locale(activity, choice)
    val localized = remember(activity, systemConfiguration, locale) {
        ContextThemeWrapper(activity, 0).apply {
            applyOverrideConfiguration(Configuration().apply {
                fontScale = 0f
                setLocale(locale)
            })
        }
    }
    val configuration = localized.resources.configuration
    CompositionLocalProvider(
        LocalContext provides localized,
        LocalConfiguration provides configuration,
        // Dialogs and bottom sheets have their own LocalContext. Share string resources across those windows.
        LocalResources provides localized.resources,
        LocalLayoutDirection provides if (configuration.layoutDirection == View.LAYOUT_DIRECTION_RTL) LayoutDirection.Rtl else LayoutDirection.Ltr,
        content = content,
    )
}
