package com.github.vertesan.solis_patch.ui

import android.content.Context
import androidx.activity.compose.BackHandler
import androidx.activity.ComponentActivity
import androidx.annotation.DrawableRes
import androidx.annotation.StringRes
import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.saveable.rememberSaveableStateHolder
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.res.painterResource
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.semantics.heading
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.lifecycle.Lifecycle
import androidx.lifecycle.repeatOnLifecycle
import com.github.vertesan.solis_patch.R
import com.github.vertesan.solis_patch.config.Appearance
import com.github.vertesan.solis_patch.config.AppLanguage
import kotlinx.coroutines.delay
import kotlinx.coroutines.isActive

private enum class Destination(@StringRes val title: Int, @DrawableRes val icon: Int) {
    CAMERA(R.string.nav_camera, R.drawable.nav_camera),
    GRAPHICS(R.string.nav_graphics, R.drawable.nav_graphics),
    LOGS(R.string.nav_logs, R.drawable.nav_logs),
    MOTION(R.string.nav_motion, R.drawable.nav_motion),
    // Older Android saved-state bundles can contain this serialized enum value.
    PACKS(R.string.nav_tools, R.drawable.nav_tools),
    TOOLS(R.string.nav_tools, R.drawable.nav_tools),
}

private val tabs = listOf(Destination.CAMERA, Destination.GRAPHICS, Destination.MOTION, Destination.TOOLS)

@Composable
fun CompanionScreen(activity: ComponentActivity, settings: CompanionSettings, language: AppLanguage, onLanguage: (AppLanguage) -> Unit) {
    var destination by rememberSaveable { mutableStateOf(Destination.CAMERA) }
    val selectedTab = when (destination) {
        Destination.LOGS, Destination.PACKS -> Destination.TOOLS
        else -> destination
    }
    BackHandler(enabled = destination == Destination.LOGS) { destination = Destination.TOOLS }
    var appearanceOpen by rememberSaveable { mutableStateOf(false) }
    var theme by remember { mutableStateOf(Appearance.theme(activity)) }
    val operations = rememberCompanionOperations(activity)
    val pages = rememberSaveableStateHolder()
    val connected by produceState(false, activity) {
        val reports = activity.getSharedPreferences("status", Context.MODE_PRIVATE)
        activity.lifecycle.repeatOnLifecycle(Lifecycle.State.STARTED) {
            while (isActive) {
                value = System.currentTimeMillis() - reports.getLong("time", 0) in 0L..10_000L
                delay(2_000)
            }
        }
    }

    SolisTheme(activity, theme) {
        val colors = MaterialTheme.colorScheme
        Surface(Modifier.fillMaxSize(), color = colors.background) {
            BoxWithConstraints(Modifier.fillMaxSize().windowInsetsPadding(WindowInsets.safeDrawing)) {
                val wide = maxWidth >= 600.dp
                val generous = maxWidth >= 840.dp
                val margin = if (generous) 36.dp else if (wide) 24.dp else 16.dp
                Column(Modifier.fillMaxSize()) {
                    Row(Modifier.weight(1f).fillMaxWidth()) {
                        if (wide) {
                            NavigationRail(containerColor = colors.surface, windowInsets = WindowInsets(0, 0, 0, 0)) {
                                Column(Modifier.verticalScroll(rememberScrollState()), horizontalAlignment = Alignment.CenterHorizontally) {
                                    for (item in tabs) {
                                        NavigationRailItem(
                                            selected = item == selectedTab, onClick = { destination = item },
                                            icon = { Icon(painterResource(item.icon), null) },
                                            label = { Text(stringResource(item.title)) },
                                        )
                                    }
                                }
                            }
                            VerticalDivider(color = colors.outlineVariant)
                        }
                        Column(Modifier.weight(1f).fillMaxHeight(), horizontalAlignment = Alignment.CenterHorizontally) {
                            Row(
                                Modifier.widthIn(max = 1040.dp).fillMaxWidth().padding(start = margin, end = margin - 8.dp, top = 6.dp, bottom = 4.dp),
                                verticalAlignment = Alignment.CenterVertically,
                                horizontalArrangement = Arrangement.spacedBy(10.dp),
                            ) {
                                Image(painterResource(R.drawable.ic_solis), null,
                                    Modifier.size(34.dp))
                                Text(stringResource(R.string.app_name), Modifier.weight(1f),
                                    style = MaterialTheme.typography.titleLarge, maxLines = 1, overflow = TextOverflow.Ellipsis)
                                ConnectionBadge(connected)
                                IconButton(onClick = {
                                    appearanceOpen = true
                                }) {
                                    Icon(painterResource(R.drawable.ic_preferences), stringResource(R.string.appearance_title))
                                }
                            }
                            Box(Modifier.widthIn(max = 1040.dp).fillMaxWidth().padding(horizontal = margin)) {
                                OperationStatus(operations)
                            }
                            pages.SaveableStateProvider(if (destination == Destination.PACKS) Destination.TOOLS.name else destination.name) {
                                Column(
                                    Modifier.widthIn(max = 1040.dp).fillMaxWidth().verticalScroll(rememberScrollState())
                                        .padding(start = margin, end = margin, top = 12.dp, bottom = 28.dp),
                                    verticalArrangement = Arrangement.spacedBy(16.dp),
                                ) {
                                    if (destination == Destination.LOGS) {
                                        TextButton(onClick = { destination = Destination.TOOLS }) {
                                            Text(stringResource(R.string.back_to_tools))
                                        }
                                    }
                                    Text(stringResource(destination.title), Modifier.semantics { heading() },
                                        style = MaterialTheme.typography.headlineLarge)
                                    val snapshot = settings.values
                                    when (destination) {
                                        Destination.CAMERA -> CameraPage(snapshot, settings::change, settings::resetCamera)
                                        Destination.GRAPHICS -> GraphicsPage(snapshot, settings::change, settings::preset)
                                        Destination.LOGS -> DiagnosticsPage(operations, snapshot, settings::change)
                                        Destination.MOTION -> MotionPage(snapshot, settings::change, settings::resetMotion)
                                        Destination.TOOLS, Destination.PACKS -> ToolsPage(operations, snapshot, settings::change, settings::resetAll) {
                                            destination = Destination.LOGS
                                        }
                                    }
                                }
                            }
                        }
                    }
                    if (!wide) {
                        HorizontalDivider(color = colors.outlineVariant)
                        NavigationBar(containerColor = colors.surface, windowInsets = WindowInsets(0, 0, 0, 0)) {
                            for (item in tabs) {
                                NavigationBarItem(
                                    selected = item == selectedTab, onClick = { destination = item },
                                    icon = { Icon(painterResource(item.icon), null) },
                                    label = { Text(stringResource(item.title), maxLines = 2, overflow = TextOverflow.Ellipsis) },
                                )
                            }
                        }
                    }
                }
            }
        }
        if (appearanceOpen) {
            AppearanceSheet(
                language = language, theme = theme,
                onLanguage = onLanguage,
                onTheme = { theme = it; Appearance.setTheme(activity, it) },
                onDismiss = { appearanceOpen = false },
            )
        }
    }
}

@Composable
private fun ConnectionBadge(connected: Boolean) {
    val colors = MaterialTheme.colorScheme
    val label = stringResource(if (connected) R.string.connection_online else R.string.connection_offline)
    Surface(
        shape = CircleShape,
        color = if (connected) colors.primaryContainer else colors.surfaceContainerHigh,
        contentColor = if (connected) colors.onPrimaryContainer else colors.onSurfaceVariant,
    ) {
        Row(
            Modifier.padding(horizontal = 10.dp, vertical = 6.dp),
            verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(6.dp),
        ) {
            Box(Modifier.size(7.dp).background(if (connected) colors.primary else colors.outline, CircleShape))
            Text(label, style = MaterialTheme.typography.labelMedium, fontWeight = FontWeight.Medium)
        }
    }
}
