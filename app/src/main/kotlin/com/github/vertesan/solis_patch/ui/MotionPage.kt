package com.github.vertesan.solis_patch.ui

import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.ui.res.stringResource
import com.github.vertesan.solis_patch.R
import com.github.vertesan.solis_patch.config.MotionSettings
import org.json.JSONObject

@Composable
internal fun MotionPage(settings: JSONObject, onChange: (String, Any) -> Unit, onReset: () -> Unit) {
    Note(stringResource(R.string.motion_scene_hint))
    OutlinedButton(onClick = onReset) { Text(stringResource(R.string.reset_motion)) }
    SettingsGroups(MotionSettings.sections, settings, onChange)
}
