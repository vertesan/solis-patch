package com.github.vertesan.solis_patch.ui

import androidx.compose.foundation.layout.*
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.ui.Modifier
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.unit.dp
import com.github.vertesan.solis_patch.R
import com.github.vertesan.solis_patch.config.CameraMode
import com.github.vertesan.solis_patch.config.SettingsSchema
import org.json.JSONObject

@Composable
fun CameraPage(
    settings: JSONObject,
    onChange: (String, Any) -> Unit,
    onReset: () -> Unit,
) {
    val mode = SettingsSchema.selectedMode(settings)
    Column(Modifier.fillMaxWidth(), verticalArrangement = Arrangement.spacedBy(22.dp)) {
        Surface(
            modifier = Modifier.fillMaxWidth(),
            shape = MaterialTheme.shapes.extraLarge,
            color = MaterialTheme.colorScheme.primaryContainer,
        ) {
            SettingsPanel(SettingsSchema.cameraSetup, settings, onChange)
        }
        SettingsSection(R.string.control_group_quick) {
            Column(Modifier.padding(horizontal = 16.dp, vertical = 12.dp)) {
                val resetHelp = when (mode) {
                    CameraMode.FREE -> R.string.control_reset_free
                    CameraMode.FOLLOW -> R.string.control_reset_follow
                    CameraMode.FIRST_PERSON -> R.string.control_reset_first
                }
                Text(
                    stringResource(resetHelp, mode.defaultFov),
                    style = MaterialTheme.typography.bodySmall,
                    color = MaterialTheme.colorScheme.onSurfaceVariant,
                )
                FilledTonalButton(onClick = onReset, modifier = Modifier.padding(top = 8.dp)) {
                    Text(stringResource(R.string.control_reset))
                }
            }
        }
        key(mode) { SettingsGroups(SettingsSchema.cameraSections(mode), settings, onChange) }
        CameraControlsReference()
        SettingsSection(R.string.control_group_dressing_room) {
            SettingsPanel(SettingsSchema.dressingRoom, settings, onChange)
        }
    }
}

@Composable
private fun CameraControlsReference() {
    var visible by rememberSaveable { mutableStateOf(false) }
    OutlinedButton(onClick = { visible = true }) { Text(stringResource(R.string.control_reference)) }
    if (!visible) return
    AlertDialog(
        onDismissRequest = { visible = false },
        title = { Text(stringResource(R.string.control_reference)) },
        text = {
            Column(Modifier.verticalScroll(rememberScrollState()), verticalArrangement = Arrangement.spacedBy(8.dp)) {
                Text(stringResource(R.string.control_keyboard), style = MaterialTheme.typography.titleSmall)
                Text(stringResource(R.string.control_key_help), style = MaterialTheme.typography.bodyMedium)
                Spacer(Modifier.height(4.dp))
                Text(stringResource(R.string.control_controller), style = MaterialTheme.typography.titleSmall)
                Text(stringResource(R.string.control_pad_help), style = MaterialTheme.typography.bodyMedium)
            }
        },
        confirmButton = { TextButton(onClick = { visible = false }) { Text(stringResource(R.string.control_close)) } },
    )
}
