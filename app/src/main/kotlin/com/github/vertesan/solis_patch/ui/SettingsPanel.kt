package com.github.vertesan.solis_patch.ui

import androidx.annotation.StringRes
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.selection.toggleable
import androidx.compose.foundation.text.KeyboardOptions
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalConfiguration
import androidx.compose.ui.platform.LocalDensity
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.res.painterResource
import androidx.compose.ui.semantics.Role
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.semantics.stateDescription
import androidx.compose.ui.text.input.KeyboardType
import androidx.compose.ui.unit.dp
import com.github.vertesan.solis_patch.R
import com.github.vertesan.solis_patch.config.OrbitDistance
import com.github.vertesan.solis_patch.config.SettingsSchema.Section
import com.github.vertesan.solis_patch.config.SettingsSchema.Setting
import org.json.JSONObject
import java.text.NumberFormat
import java.text.ParsePosition
import kotlin.math.roundToInt

@Composable
fun SettingsSection(@StringRes title: Int, content: @Composable ColumnScope.() -> Unit) {
    Column(Modifier.fillMaxWidth(), verticalArrangement = Arrangement.spacedBy(8.dp)) {
        Text(stringResource(title), style = MaterialTheme.typography.titleMedium)
        Surface(
            modifier = Modifier.fillMaxWidth(),
            shape = MaterialTheme.shapes.large,
            color = MaterialTheme.colorScheme.surfaceContainerLow,
        ) { Column(content = content) }
    }
}

@Composable
internal fun SettingsGroups(sections: List<Section>, settings: JSONObject, onChange: (String, Any) -> Unit) {
    BoxWithConstraints(Modifier.fillMaxWidth()) {
        val columns = if (maxWidth >= 620.dp * LocalDensity.current.fontScale.coerceAtLeast(1f)) 2 else 1
        Row(horizontalArrangement = Arrangement.spacedBy(16.dp)) {
            repeat(columns) { column ->
                Column(Modifier.weight(1f), verticalArrangement = Arrangement.spacedBy(20.dp)) {
                    sections.forEachIndexed { index, section ->
                        if (index % columns == column) key(section.title) {
                            SettingsSection(section.title) { SettingsPanel(section.items, settings, onChange) }
                        }
                    }
                }
            }
        }
    }
}

@Composable
fun SettingsPanel(items: List<Setting>, settings: JSONObject, onChange: (String, Any) -> Unit) {
    Column(Modifier.fillMaxWidth()) {
        items.forEachIndexed { index, setting ->
            key(setting.key) {
                if (index > 0) HorizontalDivider(
                    Modifier.padding(horizontal = 16.dp),
                    color = MaterialTheme.colorScheme.outlineVariant,
                )
                when {
                    setting.initial is Boolean -> ToggleSetting(setting, settings.optBoolean(setting.key, setting.initial), onChange)
                    setting.choices != null -> ChoiceSetting(setting, settings.optInt(setting.key, setting.initial as Int), onChange)
                    else -> NumberSetting(setting, settings.optDouble(setting.key, (setting.initial as Number).toDouble()), onChange)
                }
            }
        }
    }
}

@Composable
private fun SettingLabel(setting: Setting, modifier: Modifier = Modifier) {
    Column(modifier, verticalArrangement = Arrangement.spacedBy(3.dp)) {
        Text(stringResource(setting.title), style = MaterialTheme.typography.titleSmall)
        setting.detail?.let { id ->
            val text = if (id == R.string.control_distance_help) {
                val format = valueFormat()
                stringResource(id, format.format(OrbitDistance.PORTRAIT), format.format(OrbitDistance.LANDSCAPE))
            } else stringResource(id)
            Text(text, style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant)
        }
    }
}

@Composable
private fun ToggleSetting(setting: Setting, checked: Boolean, onChange: (String, Any) -> Unit) {
    Row(
        Modifier.fillMaxWidth().toggleable(checked, role = Role.Switch, onValueChange = { onChange(setting.key, it) })
            .padding(horizontal = 16.dp, vertical = 14.dp),
        verticalAlignment = Alignment.CenterVertically,
        horizontalArrangement = Arrangement.spacedBy(16.dp),
    ) {
        SettingLabel(setting, Modifier.weight(1f))
        Switch(checked = checked, onCheckedChange = null)
    }
}

@OptIn(ExperimentalLayoutApi::class, ExperimentalMaterial3Api::class)
@Composable
private fun ChoiceSetting(setting: Setting, selected: Int, onChange: (String, Any) -> Unit) {
    val options = requireNotNull(setting.choices)
    val title = stringResource(setting.title)
    Column(Modifier.fillMaxWidth().padding(horizontal = 16.dp, vertical = 12.dp)) {
        SettingLabel(setting)
        if (options.size <= 4) {
            FlowRow(
                Modifier.padding(top = 4.dp),
                horizontalArrangement = Arrangement.spacedBy(8.dp),
            ) {
                options.forEachIndexed { index, resource ->
                    ChoiceChip(
                        selected = selected == index,
                        onClick = { if (selected != index) onChange(setting.key, index) },
                        label = stringResource(resource),
                    )
                }
            }
        } else {
            var expanded by remember { mutableStateOf(false) }
            Box(Modifier.padding(top = 6.dp)) {
                val current = stringResource(options[selected.coerceIn(options.indices)])
                OutlinedButton(
                    onClick = { expanded = true },
                    modifier = Modifier.semantics { contentDescription = title; stateDescription = current },
                ) {
                    Text(current)
                    Spacer(Modifier.width(8.dp))
                    ExposedDropdownMenuDefaults.TrailingIcon(expanded)
                }
                DropdownMenu(expanded = expanded, onDismissRequest = { expanded = false }) {
                    options.forEachIndexed { index, res ->
                        DropdownMenuItem(
                            text = { Text(stringResource(res)) },
                            onClick = {
                                expanded = false
                                if (selected != index) onChange(setting.key, index)
                            },
                        )
                    }
                }
            }
        }
    }
}

@Composable
internal fun ChoiceChip(selected: Boolean, onClick: () -> Unit, label: String) {
    val colors = MaterialTheme.colorScheme
    FilterChip(
        selected = selected,
        onClick = onClick,
        label = { Text(label) },
        colors = FilterChipDefaults.filterChipColors(
            selectedContainerColor = colors.primary,
            selectedLabelColor = colors.onPrimary,
        ),
        horizontalArrangement = Arrangement.Center,
        contentPadding = PaddingValues(horizontal = 14.dp),
    )
}

@Composable
private fun valueFormat(): NumberFormat {
    val locale = LocalConfiguration.current.locales[0]
    return remember(locale) {
        NumberFormat.getNumberInstance(locale).apply { maximumFractionDigits = 3; isGroupingUsed = false }
    }
}

@Composable
private fun NumberSetting(setting: Setting, value: Double, onChange: (String, Any) -> Unit) {
    val format = valueFormat()
    val title = stringResource(setting.title)
    val integral = setting.initial is Int
    val number = format.format(value)
    val stops = requireNotNull(setting.slider)
    fun select(stop: Double) {
        if (stop != value) onChange(setting.key, if (integral) stop.roundToInt() else stop)
    }
    var editing by rememberSaveable { mutableStateOf(false) }
    Column(Modifier.fillMaxWidth().padding(horizontal = 16.dp, vertical = 10.dp)) {
        Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(12.dp)) {
            SettingLabel(setting, Modifier.weight(1f))
            val editLabel = stringResource(R.string.control_edit_value, title)
            OutlinedButton(
                onClick = { editing = true },
                modifier = Modifier.semantics { contentDescription = editLabel; stateDescription = number },
                contentPadding = PaddingValues(horizontal = 14.dp, vertical = 4.dp),
            ) {
                Text(number, style = MaterialTheme.typography.labelLarge, maxLines = 1)
            }
        }
        Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            val previous = stops.adjacent(value, increase = false)
            val next = stops.adjacent(value, increase = true)
            IconButton(enabled = previous < value, onClick = { select(previous) }) {
                Icon(painterResource(R.drawable.ic_decrease), stringResource(R.string.control_decrease, title))
            }
            val position = stops.nearest(value).toFloat()
            val sliderState = remember(stops) { SliderState(position, stops.lastIndex - 1, 0f..stops.lastIndex.toFloat()) }
            sliderState.value = position
            Slider(
                state = sliderState,
                onValueChange = { select(stops[it.roundToInt().coerceIn(0, stops.lastIndex)]) },
                modifier = Modifier.weight(1f).semantics { contentDescription = title; stateDescription = number },
                track = {
                    if (stops.lastIndex <= 20) SliderDefaults.Track(it)
                    else SliderDefaults.Track(it, drawTick = { _, _ -> })
                },
            )
            IconButton(enabled = next > value, onClick = { select(next) }) {
                Icon(painterResource(R.drawable.ic_increase), stringResource(R.string.control_increase, title))
            }
        }
    }
    if (editing) {
        var draft by rememberSaveable { mutableStateOf(number) }
        val parsed = remember(draft, format) {
            val trimmed = draft.trim()
            val position = ParsePosition(0)
            format.parse(trimmed, position)?.toDouble()?.takeIf {
                position.index == trimmed.length && it.isFinite() && it >= setting.min && it <= setting.max &&
                    (!integral || it == it.roundToInt().toDouble())
            }
        }
        AlertDialog(
            onDismissRequest = { editing = false },
            title = { Text(title) },
            text = {
                OutlinedTextField(
                    value = draft,
                    onValueChange = { draft = it },
                    label = { Text(stringResource(R.string.control_value)) },
                    supportingText = {
                        Text(stringResource(R.string.control_value_range, format.format(setting.min), format.format(setting.max)))
                    },
                    keyboardOptions = KeyboardOptions(keyboardType = when {
                        setting.min < 0 -> KeyboardType.Text // Some numeric IMEs omit the minus sign.
                        integral -> KeyboardType.Number
                        else -> KeyboardType.Decimal
                    }),
                    isError = parsed == null,
                    singleLine = true,
                    modifier = Modifier.fillMaxWidth(),
                )
            },
            confirmButton = {
                TextButton(enabled = parsed != null, onClick = {
                    parsed?.let { onChange(setting.key, if (integral) it.roundToInt() else it) }
                    editing = false
                }) { Text(stringResource(R.string.control_apply)) }
            },
            dismissButton = {
                TextButton(onClick = { editing = false }) { Text(stringResource(R.string.control_cancel)) }
            },
        )
    }
}
