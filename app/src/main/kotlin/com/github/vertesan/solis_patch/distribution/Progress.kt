package com.github.vertesan.solis_patch.distribution
enum class WorkStage { READ_MANIFEST, INSTALL, COPY, EXTRACT, SIGN, FINISH, EXPORT, PATCH }

/** Called on the worker thread. Return quickly; post UI updates to the main thread. */
fun interface Progress {
    fun update(stage: WorkStage, completed: Long, total: Long)

    companion object {
        @JvmField val NONE = Progress { _, _, _ -> }
    }
}
