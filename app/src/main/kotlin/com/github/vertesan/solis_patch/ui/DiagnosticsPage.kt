package com.github.vertesan.solis_patch.ui

import android.content.SharedPreferences
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.text.selection.SelectionContainer
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.unit.dp
import com.github.vertesan.solis_patch.R
import com.github.vertesan.solis_patch.config.SettingsSchema
import com.github.vertesan.solis_patch.runtime.HookMessages
import org.json.JSONObject

@Composable
fun DiagnosticsPage(operations: CompanionOperations, settings: JSONObject, onChange: (String, Any) -> Unit) {
    val context = LocalContext.current
    val prefs = remember(context) { context.getSharedPreferences("status", 0) }
    var raw by remember(prefs) { mutableStateOf(prefs.getString("json", "{}").orEmpty()) }
    DisposableEffect(prefs) {
        val listener = SharedPreferences.OnSharedPreferenceChangeListener { _, key ->
            if (key == "json") raw = prefs.getString("json", "{}").orEmpty()
        }
        prefs.registerOnSharedPreferenceChangeListener(listener)
        raw = prefs.getString("json", "{}").orEmpty()
        onDispose { prefs.unregisterOnSharedPreferenceChangeListener(listener) }
    }
    val rows = remember(raw) {
        runCatching {
            val json = JSONObject(raw)
            json.keys().asSequence().sorted().map { it to json.optString(it) }.toList()
        }.getOrDefault(emptyList())
    }
    val busy by operations.tasks.progress.collectAsState()
    var expanded by rememberSaveable { mutableStateOf(false) }
    OperationCard(R.string.op_capture_logs) {
        SettingsPanel(SettingsSchema.DIAGNOSTICS, settings, onChange)
        OutlinedButton(enabled = busy == null, onClick = { operations.choose(DocumentAction.EXPORT_LOGS) }) {
            Text(stringResource(R.string.op_export_diagnostics))
        }
    }
    OperationCard(R.string.op_hook_status) {
        if (rows.isEmpty()) Note(stringResource(R.string.op_wait_for_report))
        else {
            Note(stringResource(R.string.op_hook_count, rows.size))
            TextButton(onClick = { expanded = !expanded }) {
                Text(stringResource(if (expanded) R.string.op_hide_report else R.string.op_show_report))
            }
            if (expanded) SelectionContainer {
                Column(verticalArrangement = Arrangement.spacedBy(10.dp)) {
                    for ((feature, message) in rows) {
                        Text(HookMessages.title(context, feature), style = MaterialTheme.typography.titleSmall)
                        Note(HookMessages.describe(context, feature, message))
                        HorizontalDivider()
                    }
                }
            }
        }
    }
}
