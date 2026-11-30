package com.github.vertesan.solis_patch.ui

import androidx.compose.foundation.layout.*
import androidx.compose.material3.*
import androidx.compose.runtime.Composable
import androidx.compose.ui.Modifier
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.unit.dp
import com.github.vertesan.solis_patch.R
import com.github.vertesan.solis_patch.config.GraphicsPreset
import com.github.vertesan.solis_patch.config.SettingsSchema
import org.json.JSONObject

@OptIn(ExperimentalLayoutApi::class)
@Composable
fun GraphicsPage(settings: JSONObject, onChange: (String, Any) -> Unit, onPreset: (GraphicsPreset) -> Unit) {
    Column(Modifier.fillMaxWidth(), verticalArrangement = Arrangement.spacedBy(22.dp)) {
        SettingsSection(R.string.control_group_presets) {
            FlowRow(
                Modifier.fillMaxWidth().padding(horizontal = 16.dp, vertical = 12.dp),
                horizontalArrangement = Arrangement.spacedBy(8.dp),
            ) {
                GraphicsPreset.entries.forEach { preset ->
                    val selected = settings.optBoolean("graphicsEnabled") &&
                        settings.optDouble("renderScale") == preset.scale &&
                        settings.optInt("qualityLevel") == preset.unityQualityIndex &&
                        settings.optInt("maxBufferPixel") == preset.maxPixels &&
                        settings.optInt("reflectionQuality") == preset.reflection.id &&
                        settings.optInt("lodQuality") == preset.lod.id
                    ChoiceChip(
                        selected = selected,
                        onClick = { onPreset(preset) },
                        label = stringResource(preset.labelRes),
                    )
                }
            }
        }
        SettingsGroups(SettingsSchema.graphicsSections, settings, onChange)
    }
}
