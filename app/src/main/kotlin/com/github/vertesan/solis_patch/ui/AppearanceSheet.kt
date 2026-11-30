package com.github.vertesan.solis_patch.ui

import androidx.compose.foundation.layout.*
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.selection.selectable
import androidx.compose.foundation.selection.selectableGroup
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.*
import androidx.compose.runtime.Composable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.res.painterResource
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.semantics.Role
import androidx.compose.ui.unit.dp
import com.github.vertesan.solis_patch.R
import com.github.vertesan.solis_patch.config.AppLanguage
import com.github.vertesan.solis_patch.config.AppTheme

@OptIn(ExperimentalMaterial3Api::class)
@Composable
fun AppearanceSheet(
    language: AppLanguage, theme: AppTheme,
    onLanguage: (AppLanguage) -> Unit, onTheme: (AppTheme) -> Unit, onDismiss: () -> Unit,
) {
    ModalBottomSheet(onDismissRequest = onDismiss, sheetState = rememberModalBottomSheetState(skipPartiallyExpanded = true)) {
        Column(Modifier.fillMaxWidth().verticalScroll(rememberScrollState()).padding(horizontal = 24.dp)) {
            Row(verticalAlignment = Alignment.CenterVertically) {
                Text(stringResource(R.string.appearance_title), Modifier.weight(1f), style = MaterialTheme.typography.headlineSmall)
                IconButton(onClick = onDismiss) {
                    Icon(painterResource(R.drawable.ic_close), stringResource(R.string.dismiss_appearance))
                }
            }
            Spacer(Modifier.height(20.dp))
            Text(stringResource(R.string.preference_theme), style = MaterialTheme.typography.titleSmall)
            Spacer(Modifier.height(8.dp))
            SingleChoiceSegmentedButtonRow(Modifier.fillMaxWidth()) {
                AppTheme.entries.forEachIndexed { index, item ->
                    SegmentedButton(
                        selected = theme == item, onClick = { onTheme(item) },
                        shape = SegmentedButtonDefaults.itemShape(index, AppTheme.entries.size),
                    ) { Text(stringResource(item.label)) }
                }
            }
            Spacer(Modifier.height(24.dp))
            Text(stringResource(R.string.preference_language), style = MaterialTheme.typography.titleSmall)
            Column(Modifier.fillMaxWidth().selectableGroup().padding(vertical = 6.dp)) {
                for (item in AppLanguage.entries) {
                    Row(
                        Modifier.fillMaxWidth().heightIn(min = 48.dp)
                            .selectable(language == item, role = Role.RadioButton, onClick = { onLanguage(item) })
                            .padding(horizontal = 8.dp, vertical = 8.dp),
                        verticalAlignment = Alignment.CenterVertically,
                        horizontalArrangement = Arrangement.spacedBy(14.dp),
                    ) {
                        RadioButton(selected = language == item, onClick = null)
                        Text(stringResource(item.label), style = MaterialTheme.typography.bodyLarge)
                    }
                }
            }
            Spacer(Modifier.height(12.dp))
        }
    }
}
