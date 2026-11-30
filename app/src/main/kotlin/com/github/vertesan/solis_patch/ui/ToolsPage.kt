package com.github.vertesan.solis_patch.ui

import android.content.SharedPreferences
import androidx.compose.foundation.layout.*
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.res.stringResource
import com.github.vertesan.solis_patch.R
import com.github.vertesan.solis_patch.config.SettingsSchema
import com.github.vertesan.solis_patch.distribution.InstallReceiver
import com.github.vertesan.solis_patch.distribution.Patcher
import org.json.JSONObject

private enum class ToolConfirmation { INSTALL, CLEAR, KEY, RESET }

@Composable
fun ToolsPage(operations: CompanionOperations, settings: JSONObject, onChange: (String, Any) -> Unit, onResetAll: () -> Unit, onLogs: () -> Unit) {
    val context = LocalContext.current
    val tasks = operations.tasks
    val running by tasks.progress.collectAsState()
    val idle = running == null
    var confirmation by rememberSaveable { mutableStateOf<ToolConfirmation?>(null) }
    OutlinedButton(onClick = onLogs) { Text(stringResource(R.string.nav_logs)) }
    CustomServerCard(settings, onChange)
    OperationCard(R.string.op_game) {
        Button(onClick = operations::launchGame) { Text(stringResource(R.string.op_open_game)) }
    }
    OperationCard(R.string.op_module_settings) { SettingsPanel(SettingsSchema.GENERAL, settings, onChange) }
    val prefs = remember(context) { context.getSharedPreferences("patch-ui", 0) }
    var embed by rememberSaveable { mutableStateOf(prefs.getBoolean("integrated", true)) }
    var debug by rememberSaveable { mutableStateOf(prefs.getBoolean("debug", false)) }
    var level by rememberSaveable { mutableIntStateOf(prefs.getInt("bypass", Patcher.SignatureCompatibility.DISABLED.id)) }
    var menu by remember { mutableStateOf(false) }
    val compat = Patcher.SignatureCompatibility.entries
    val selected = compat.firstOrNull { it.id == level } ?: Patcher.SignatureCompatibility.DISABLED
    OperationCard(R.string.op_patch_game) {
        Note(stringResource(R.string.op_patch_hint, Patcher.ENGINE_VERSION))
        ToggleRow(R.string.op_embed_module, embed) { embed = it; prefs.edit().putBoolean("integrated", it).apply() }
        ToggleRow(R.string.op_debug_game, debug) { debug = it; prefs.edit().putBoolean("debug", it).apply() }
        Text(stringResource(R.string.op_signature), style = MaterialTheme.typography.labelLarge)
        Box {
            OutlinedButton(onClick = { menu = true }) { Text(stringResource(selected.label())) }
            DropdownMenu(expanded = menu, onDismissRequest = { menu = false }) {
                compat.forEach { item ->
                    DropdownMenuItem(text = { Text(stringResource(item.label())) }, onClick = {
                        level = item.id; prefs.edit().putInt("bypass", item.id).apply(); menu = false
                    })
                }
            }
        }
        Button(enabled = idle, onClick = { operations.choose(DocumentAction.PATCH) }) { Text(stringResource(R.string.op_select_apks)) }
    }
    OperationCard(R.string.op_saved_game) {
        val installPrefs = remember(context) { context.getSharedPreferences("installer", 0) }
        var installStatus by remember(context) { mutableStateOf(InstallReceiver.lastStatus(context)) }
        DisposableEffect(context) {
            val listener = SharedPreferences.OnSharedPreferenceChangeListener { _, _ ->
                installStatus = InstallReceiver.lastStatus(context)
            }
            installPrefs.registerOnSharedPreferenceChangeListener(listener)
            installStatus = InstallReceiver.lastStatus(context)
            onDispose { installPrefs.unregisterOnSharedPreferenceChangeListener(listener) }
        }
        Note(installStatus)
        FilledTonalButton(enabled = idle, onClick = { confirmation = ToolConfirmation.INSTALL }) { Text(stringResource(R.string.op_install_apks)) }
        OutlinedButton(enabled = idle, onClick = { operations.choose(DocumentAction.EXPORT_GAME) }) { Text(stringResource(R.string.op_export_apks)) }
        TextButton(enabled = idle, onClick = { confirmation = ToolConfirmation.CLEAR }) { Text(stringResource(R.string.op_clear_apks)) }
    }
    OperationCard(R.string.op_maintenance) {
        OutlinedButton(enabled = idle, onClick = { confirmation = ToolConfirmation.KEY }) { Text(stringResource(R.string.op_backup_key)) }
        TextButton(onClick = { confirmation = ToolConfirmation.RESET }) { Text(stringResource(R.string.op_reset_settings)) }
    }
    val dismiss = { confirmation = null }
    when (confirmation) {
        ToolConfirmation.INSTALL -> ConfirmAction(R.string.op_install_apks, R.string.op_install_detail, R.string.op_continue, dismiss, operations::requestInstall)
        ToolConfirmation.CLEAR -> ConfirmAction(R.string.op_clear_apks, R.string.op_clear_apks_detail, R.string.op_clear, dismiss, tasks::clearOutputs)
        ToolConfirmation.KEY -> ConfirmAction(R.string.op_backup_key, R.string.op_key_detail, R.string.op_continue, dismiss) { operations.choose(DocumentAction.EXPORT_KEY) }
        ToolConfirmation.RESET -> ConfirmAction(R.string.op_reset_settings, R.string.op_reset_detail, R.string.op_reset, dismiss, onResetAll)
        null -> Unit
    }
}

private fun Patcher.SignatureCompatibility.label() = when (this) {
    Patcher.SignatureCompatibility.DISABLED -> R.string.op_compat_off
    Patcher.SignatureCompatibility.PACKAGE_INFORMATION -> R.string.op_compat_package
    Patcher.SignatureCompatibility.PACKAGE_AND_APK -> R.string.op_compat_apk
}
