package com.github.vertesan.solis_patch.ui

import android.content.ClipData
import android.content.Intent
import android.net.Uri
import android.provider.Settings
import androidx.activity.ComponentActivity
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.layout.*
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.Modifier
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.unit.dp
import androidx.lifecycle.ViewModelProvider
import com.github.vertesan.solis_patch.BuildConfig
import com.github.vertesan.solis_patch.R
import com.github.vertesan.solis_patch.config.ConfigStore

class CompanionOperations internal constructor(
    internal val activity: ComponentActivity,
    internal val tasks: OperationTasks,
    internal val choose: (DocumentAction) -> Unit,
) {
    internal fun launchGame() {
        val intent = activity.packageManager.getLaunchIntentForPackage(BuildConfig.TARGET_APP)
        if (intent == null) { tasks.message(R.string.op_game_missing); return }
        intent.clipData = ClipData.newRawUri(BuildConfig.APPLICATION_ID, ConfigStore.URI)
        safelyStart(intent.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION))
    }

    internal fun requestInstall() {
        if (activity.packageManager.canRequestPackageInstalls()) tasks.install()
        else safelyStart(Intent(Settings.ACTION_MANAGE_UNKNOWN_APP_SOURCES, Uri.parse("package:" + activity.packageName)))
    }

    private fun safelyStart(intent: Intent) {
        try {
            activity.startActivity(intent)
        } catch (error: RuntimeException) {
            tasks.message(R.string.op_activity_failed)
        }
    }
}

@Composable
fun rememberCompanionOperations(activity: ComponentActivity): CompanionOperations {
    val tasks = remember(activity) { ViewModelProvider(activity)[OperationTasks::class.java] }
    // Independent registrations let Android reconnect each result to the correct command after recreation.
    val patch = rememberLauncherForActivityResult(ActivityResultContracts.OpenMultipleDocuments()) { uris ->
        tasks.document(DocumentAction.PATCH, uris)
    }
    val apk = exportLauncher(tasks, DocumentAction.EXPORT_GAME, "application/vnd.android.package-archive")
    val key = exportLauncher(tasks, DocumentAction.EXPORT_KEY)
    val logs = exportLauncher(tasks, DocumentAction.EXPORT_LOGS)
    return remember(activity, tasks) {
        CompanionOperations(activity, tasks) { request ->
            try {
                when (request) {
                    // ZIP producers often report application/octet-stream.
                    DocumentAction.PATCH -> patch.launch(arrayOf("*/*"))
                    DocumentAction.EXPORT_GAME -> apk.launch("solis-patch-game.apk")
                    DocumentAction.EXPORT_KEY -> key.launch("solis-patch-signing-backup.zip")
                    DocumentAction.EXPORT_LOGS -> logs.launch("solis-patch-diagnostics.zip")
                }
            } catch (error: android.content.ActivityNotFoundException) {
                tasks.message(R.string.op_activity_failed)
            }
        }
    }
}

@Composable
private fun exportLauncher(tasks: OperationTasks, action: DocumentAction, mimeType: String = "application/zip") =
    rememberLauncherForActivityResult(ActivityResultContracts.CreateDocument(mimeType)) { uri ->
        if (uri != null) tasks.document(action, listOf(uri))
    }

@Composable
fun OperationStatus(operations: CompanionOperations) {
    val tasks = operations.tasks
    val progress by tasks.progress.collectAsState()
    val running = progress
    val notice = tasks.notice
    if (running == null && notice == null) return
    Surface(shape = MaterialTheme.shapes.large, color = MaterialTheme.colorScheme.secondaryContainer) {
        Column(Modifier.fillMaxWidth().padding(16.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
            if (running != null) {
                Text(stringResource(running.task), style = MaterialTheme.typography.titleSmall)
                running.stage?.let { Text(stringResource(it.label()), style = MaterialTheme.typography.bodySmall) }
                if (running.fraction == null) LinearProgressIndicator(Modifier.fillMaxWidth())
                else LinearProgressIndicator(progress = { running.fraction }, modifier = Modifier.fillMaxWidth())
                TextButton(onClick = tasks::cancel) { Text(stringResource(R.string.op_cancel)) }
            } else if (notice != null) {
                Text(if (notice.argument != null) stringResource(notice.id, notice.argument) else stringResource(notice.id))
                TextButton(onClick = tasks::dismiss) { Text(stringResource(R.string.op_dismiss)) }
            }
        }
    }
}
