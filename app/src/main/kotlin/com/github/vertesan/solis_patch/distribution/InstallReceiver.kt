package com.github.vertesan.solis_patch.distribution

import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent
import android.content.pm.PackageInstaller
import android.widget.Toast
import com.github.vertesan.solis_patch.R
import com.github.vertesan.solis_patch.config.Appearance

class InstallReceiver : BroadcastReceiver() {
    override fun onReceive(context: Context, intent: Intent) {
        val status = intent.getIntExtra(PackageInstaller.EXTRA_STATUS, PackageInstaller.STATUS_FAILURE)
        val outcome = when (status) {
            PackageInstaller.STATUS_PENDING_USER_ACTION -> {
                val confirmation: Intent? = intent.getParcelableExtra(Intent.EXTRA_INTENT)
                try {
                    if (confirmation == null) Outcome.NO_DIALOG else {
                        context.startActivity(confirmation.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK))
                        Outcome.PENDING
                    }
                } catch (_: RuntimeException) { Outcome.NO_DIALOG }
            }
            PackageInstaller.STATUS_SUCCESS -> Outcome.INSTALLED
            else -> Outcome.FAILED
        }
        val diagnostic = if (outcome == Outcome.FAILED)
            intent.getStringExtra(PackageInstaller.EXTRA_STATUS_MESSAGE)?.trim()?.take(512)?.takeIf { it.isNotEmpty() }
        else null
        context.getSharedPreferences("installer", Context.MODE_PRIVATE).edit()
            .putString("outcome", outcome.name).putInt("code", status)
            .putString("detail", diagnostic)
            .remove("status").apply()
        Toast.makeText(context, describe(Appearance.localized(context), outcome, status), Toast.LENGTH_LONG).show()
    }

    private enum class Outcome { PENDING, NO_DIALOG, INSTALLED, FAILED }

    companion object {
        fun lastStatus(context: Context): String {
            val prefs = context.getSharedPreferences("installer", Context.MODE_PRIVATE)
            val outcome = Outcome.entries.firstOrNull { it.name == prefs.getString("outcome", null) }
            if (outcome != null) {
                val summary = describe(context, outcome, prefs.getInt("code", 0))
                val detail = prefs.getString("detail", null)
                return if (outcome == Outcome.FAILED && !detail.isNullOrBlank()) "$summary\n$detail" else summary
            }
            // Before structured outcomes, these English prefixes were the stored wire format.
            val legacy = prefs.getString("status", null) ?: return context.getString(R.string.op_no_install)
            return when {
                legacy == "Confirm installation in the Android dialog" -> describe(context, Outcome.PENDING, 0)
                legacy == "Game installed successfully" -> describe(context, Outcome.INSTALLED, 0)
                legacy.startsWith("Could not open installation confirmation") ||
                    legacy == "Android did not supply an installation confirmation" -> describe(context, Outcome.NO_DIALOG, 0)
                legacy.startsWith("Installation failed (") -> {
                    val code = legacy.substringAfter('(').substringBefore(')').toIntOrNull() ?: return legacy
                    val detail = legacy.substringAfter("): ", "").trim().take(512)
                    val summary = describe(context, Outcome.FAILED, code)
                    if (detail.isEmpty() || detail == "No details") summary else "$summary\n$detail"
                }
                else -> legacy
            }
        }

        private fun describe(context: Context, outcome: Outcome, code: Int) = when (outcome) {
            Outcome.PENDING -> context.getString(R.string.op_pending_install)
            Outcome.NO_DIALOG -> context.getString(R.string.op_install_dialog_failed)
            Outcome.INSTALLED -> context.getString(R.string.op_install_success)
            Outcome.FAILED -> context.getString(R.string.op_install_failed, code)
        }
    }
}
