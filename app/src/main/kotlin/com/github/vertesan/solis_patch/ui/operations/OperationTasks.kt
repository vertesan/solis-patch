package com.github.vertesan.solis_patch.ui

import android.app.Application
import android.net.Uri
import android.util.Log
import androidx.annotation.StringRes
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import androidx.lifecycle.AndroidViewModel
import androidx.lifecycle.viewModelScope
import com.github.vertesan.solis_patch.BuildConfig
import com.github.vertesan.solis_patch.R
import com.github.vertesan.solis_patch.distribution.*
import java.io.File
import kotlinx.coroutines.*
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.asStateFlow

internal data class OpText(@StringRes val id: Int, val argument: String? = null)
internal data class OpProgress(@StringRes val task: Int, val stage: WorkStage? = null, val fraction: Float? = null)
internal enum class DocumentAction { PATCH, EXPORT_GAME, EXPORT_KEY, EXPORT_LOGS }

/** Owns blocking work across activity, language and window-size changes. No activity or picker is retained. */
internal class OperationTasks(application: Application) : AndroidViewModel(application) {
    private val app = application
    private val taskProgress = MutableStateFlow<OpProgress?>(null)
    val progress = taskProgress.asStateFlow()
    var notice by mutableStateOf<OpText?>(null)
        private set
    private var work: Job? = null

    private fun Exception.toMessage(): OpText = when (this) {
        is OperationException -> userMessage()
        is SecurityException -> OpText(R.string.op_permission_denied)
        else -> {
            Log.w(BuildConfig.LOG_TAG, "Companion operation failed: ${javaClass.simpleName}")
            OpText(R.string.op_failed)
        }
    }

    fun dismiss() { notice = null }
    fun message(@StringRes id: Int) { notice = OpText(id) }
    fun cancel() { work?.cancel() }

    private fun submit(@StringRes title: Int, block: (Progress) -> OpText?) {
        if (work?.isCompleted == false) return
        notice = null
        taskProgress.value = OpProgress(title)
        work = viewModelScope.launch {
            val reporter = Progress { stage, done, total ->
                taskProgress.value = OpProgress(title, stage,
                    if (total > 0) (done.toDouble() / total).toFloat().coerceIn(0f, 1f) else null)
            }
            try {
                notice = runInterruptible(Dispatchers.IO) { block(reporter) }
            } catch (cancelled: CancellationException) {
                notice = OpText(R.string.op_cancelled)
                throw cancelled
            } catch (failure: Exception) {
                notice = if (isActive) failure.toMessage() else OpText(R.string.op_cancelled)
            } finally {
                taskProgress.value = null
            }
        }
    }

    fun document(action: DocumentAction, uris: List<Uri>) {
        val file = uris.firstOrNull() ?: return
        when (action) {
            DocumentAction.PATCH -> submit(R.string.op_patch_game) {
                val prefs = app.getSharedPreferences("patch-ui", 0)
                val options = Patcher.Options(prefs.getBoolean("integrated", true), prefs.getBoolean("debug", false),
                    prefs.getInt("bypass", Patcher.SignatureCompatibility.DISABLED.id))
                val result = Patcher.patch(app, uris, options, it)
                OpText(R.string.op_patch_done, result.apks.size.toString())
            }
            DocumentAction.EXPORT_GAME -> submit(R.string.op_export_apks) {
                Patcher.export(app, Patcher.latestOutputs(app), file, it)
                OpText(R.string.op_export_done)
            }
            DocumentAction.EXPORT_KEY -> submit(R.string.op_backup_key) {
                SigningKey.exportBackup(app, file)
                OpText(R.string.op_export_done)
            }
            DocumentAction.EXPORT_LOGS -> submit(R.string.op_export_diagnostics) {
                exportDiagnostics(file, it)
                OpText(R.string.op_export_done)
            }
        }
    }

    fun install() = submit(R.string.op_install_apks) {
        Installer.install(app, Patcher.latestOutputs(app), it)
        OpText(R.string.op_install_submitted)
    }
    fun clearOutputs() = submit(R.string.op_clear_apks) {
        Patcher.clearOutputs(app)
        OpText(R.string.op_apks_cleared)
    }

    private fun exportDiagnostics(destination: Uri, progress: Progress) {
        val out = app.contentResolver.openOutputStream(destination) ?: throw OperationException(Problem.DOCUMENT)
        val report = app.getSharedPreferences("status", 0).getString("json", "{}").orEmpty()
        writeDiagnosticsArchive(out, File(app.filesDir, "exports").toPath(), report, progress)
    }
}
