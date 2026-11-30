package com.github.vertesan.solis_patch.ui

import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.text.KeyboardOptions
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.ui.Modifier
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.input.KeyboardType
import com.github.vertesan.solis_patch.R
import com.github.vertesan.solis_patch.config.CustomServer
import org.json.JSONObject

@Composable
internal fun CustomServerCard(settings: JSONObject, onChange: (String, Any) -> Unit) {
    val savedMirror = settings.optString(CustomServer.KEY)
    var mirror by rememberSaveable(savedMirror) { mutableStateOf(savedMirror) }
    val origin = remember(mirror) { CustomServer.origin(mirror) }
    OperationCard(R.string.op_custom_server) {
        Note(stringResource(R.string.op_custom_server_detail))
        OutlinedTextField(value = mirror, onValueChange = { mirror = it }, modifier = Modifier.fillMaxWidth(),
            label = { Text(stringResource(R.string.op_content_origin)) }, singleLine = true,
            isError = origin == null, keyboardOptions = KeyboardOptions(keyboardType = KeyboardType.Uri),
            supportingText = if (origin == null) ({ Text(stringResource(R.string.op_content_origin_invalid)) }) else null)
        Button(enabled = origin != null && origin != savedMirror, onClick = {
            origin?.let { onChange(CustomServer.KEY, it) }
        }) { Text(stringResource(R.string.control_apply)) }
    }
}
