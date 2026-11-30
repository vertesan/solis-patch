package com.github.vertesan.solis_patch.ui

import android.graphics.Color as AndroidColor
import androidx.activity.ComponentActivity
import androidx.activity.SystemBarStyle
import androidx.activity.enableEdgeToEdge
import androidx.compose.foundation.isSystemInDarkTheme
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.*
import androidx.compose.runtime.Composable
import androidx.compose.runtime.DisposableEffect
import androidx.compose.runtime.remember
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.github.vertesan.solis_patch.config.AppTheme

private val Day = lightColorScheme(
    primary = Color(0xFF006C67), onPrimary = Color.White,
    primaryContainer = Color(0xFFABEEE4), onPrimaryContainer = Color(0xFF003D39),
    secondary = Color(0xFF47625F), secondaryContainer = Color(0xFFCEEAE4),
    onSecondaryContainer = Color(0xFF143B36), tertiary = Color(0xFF805928),
    tertiaryContainer = Color(0xFFFFDDB1), onTertiaryContainer = Color(0xFF442A08),
    background = Color(0xFFF3F7F5), onBackground = Color(0xFF172320),
    surface = Color(0xFFFAFCFA), onSurface = Color(0xFF172320),
    surfaceContainerLowest = Color.White, surfaceContainerLow = Color(0xFFEDF3F0),
    surfaceContainer = Color(0xFFE8F0EC), surfaceContainerHigh = Color(0xFFDFE9E4),
    surfaceContainerHighest = Color(0xFFD8E3DE), surfaceVariant = Color(0xFFDFE9E4),
    onSurfaceVariant = Color(0xFF43544E), outline = Color(0xFF71817A), outlineVariant = Color(0xFFC3D1CB),
)

private val Night = darkColorScheme(
    primary = Color(0xFF78DACD), onPrimary = Color(0xFF003833),
    primaryContainer = Color(0xFF124D47), onPrimaryContainer = Color(0xFFA4F2E6),
    secondary = Color(0xFFAECCC2), secondaryContainer = Color(0xFF29443E),
    onSecondaryContainer = Color(0xFFC9EBDF), tertiary = Color(0xFFEAC18A),
    tertiaryContainer = Color(0xFF544021), onTertiaryContainer = Color(0xFFFFDEAE),
    background = Color(0xFF101714), onBackground = Color(0xFFDFE9E2),
    surface = Color(0xFF151D19), onSurface = Color(0xFFDFE9E2),
    surfaceContainerLowest = Color(0xFF1A231E), surfaceContainerLow = Color(0xFF1C2621),
    surfaceContainer = Color(0xFF222E27), surfaceContainerHigh = Color(0xFF29362E),
    surfaceContainerHighest = Color(0xFF314038), surfaceVariant = Color(0xFF35433B),
    onSurfaceVariant = Color(0xFFB7C8BD), outline = Color(0xFF889A8F), outlineVariant = Color(0xFF3D5045),
)

private val Type = Typography().let {
    it.copy(
        headlineLarge = it.headlineLarge.copy(fontWeight = FontWeight.SemiBold, letterSpacing = (-1).sp),
        titleLarge = it.titleLarge.copy(fontWeight = FontWeight.SemiBold),
        titleMedium = it.titleMedium.copy(fontWeight = FontWeight.SemiBold),
    )
}

@Composable
fun SolisTheme(activity: ComponentActivity, theme: AppTheme, content: @Composable () -> Unit) {
    val dark = when (theme) {
        AppTheme.SYSTEM -> isSystemInDarkTheme()
        AppTheme.LIGHT -> false
        AppTheme.DARK -> true
    }
    val bars = remember(dark) {
        SystemBarStyle.auto(AndroidColor.TRANSPARENT, AndroidColor.TRANSPARENT) { dark }
    }
    DisposableEffect(activity, bars) {
        activity.enableEdgeToEdge(statusBarStyle = bars, navigationBarStyle = bars)
        onDispose { }
    }
    MaterialTheme(
        colorScheme = if (dark) Night else Day,
        typography = Type,
        shapes = Shapes(
            extraSmall = RoundedCornerShape(6.dp), small = RoundedCornerShape(10.dp),
            medium = RoundedCornerShape(16.dp), large = RoundedCornerShape(22.dp),
            extraLarge = RoundedCornerShape(28.dp),
        ),
        content = content,
    )
}
