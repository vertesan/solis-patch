package com.github.vertesan.solis_patch

import android.app.Activity
import android.app.Application
import android.content.Context
import android.util.Log
import android.view.KeyEvent
import android.view.MotionEvent
import com.github.vertesan.solis_patch.runtime.InputRouter
import com.github.vertesan.solis_patch.runtime.RuntimeClient
import com.github.vertesan.solis_patch.runtime.hookServiceConnections
import io.github.libxposed.api.XposedModule
import io.github.libxposed.api.XposedModuleInterface.ModuleLoadedParam
import io.github.libxposed.api.XposedModuleInterface.PackageReadyParam
import java.lang.reflect.Method
import java.util.HashSet

class SolisModule : XposedModule() {
    private val hooked: HashSet<Method> = HashSet()
    private var loaded: Boolean = false

    override fun onModuleLoaded(param: ModuleLoadedParam) {
        if (param.isSystemServer || param.processName != BuildConfig.TARGET_APP) return
        try {
            System.loadLibrary("xdl")
            System.loadLibrary("shadowhook")
            System.loadLibrary(BuildConfig.NATIVE_LIBRARY_NAME)
            loaded = true
            nativeInitialize()
            hook(Application::class.java.getDeclaredMethod("attach", Context::class.java))
                .intercept({ chain ->
                    val r = chain.proceed()
                    RuntimeClient.attach(chain.getArg(0) as Context)
                    r
                })
            hookActivity(Activity::class.java)
        } catch (error: LinkageError) {
            log(Log.ERROR, BuildConfig.LOG_TAG, "Initialization failed", error)
        } catch (error: Exception) {
            log(Log.ERROR, BuildConfig.LOG_TAG, "Initialization failed", error)
        }
    }

    override fun onPackageReady(param: PackageReadyParam) {
        if (!loaded || param.packageName != BuildConfig.TARGET_APP) return
        hookServiceConnections()
        for (name in
            arrayOf(
                "com.unity3d.player.UnityPlayerActivity",
                "com.google.firebase.MessagingUnityPlayerActivity",
            )) {
            try {
                hookActivity(Class.forName(name, false, param.classLoader))
            } catch (ignored: ClassNotFoundException) {}
        }
    }

    private fun hookActivity(type: Class<*>) {
        for (method in type.declaredMethods) {
            if (!hooked.add(method)) continue
            val name: String = method.name
            if (name.equals("onResume") && method.parameterCount == 0) {
                hook(method)
                    .intercept({ chain ->
                        val r = chain.proceed()
                        RuntimeClient.activity((chain.thisObject as Activity))
                        r
                    })
            } else if (name.equals("onPause") && method.parameterCount == 0) {
                hook(method)
                    .intercept({ chain ->
                        InputRouter.reset()
                        RuntimeClient.pause((chain.thisObject as Activity))
                        chain.proceed()
                    })
            } else if (
                name.equals("dispatchKeyEvent") &&
                    method.parameterCount == 1 &&
                    method.parameterTypes[0] == KeyEvent::class.java
            ) {
                hook(method)
                    .intercept({ chain ->
                        if (InputRouter.key((chain.getArg(0) as KeyEvent))) true
                        else chain.proceed()
                    })
            } else if (
                name.equals("dispatchGenericMotionEvent") &&
                    method.parameterCount == 1 &&
                    method.parameterTypes[0] == MotionEvent::class.java
            ) {
                hook(method)
                    .intercept({ chain ->
                        if (InputRouter.motion((chain.getArg(0) as MotionEvent))) true
                        else chain.proceed()
                    })
            }
        }
    }

    companion object {
        @JvmStatic external fun nativeInitialize(): Boolean

        @JvmStatic external fun nativeVersionedServiceUrl(url: String): String?

        @JvmStatic external fun nativeReportServiceUrlHook(platformFactory: Boolean, installed: Boolean)

        @JvmStatic external fun nativeApplySettings(json: String): Boolean

        @JvmStatic external fun nativeStatus(): String
        @JvmStatic external fun nativeAwaitStatusChange(previous: Long): Long

        @JvmStatic external fun nativeInput(x: Float, y: Float, z: Float, yaw: Float, pitch: Float)

        @JvmStatic external fun nativeAction(action: Int)
        @JvmStatic external fun nativePerformerCount(): Int

        @JvmStatic external fun nativeCameraActive(): Boolean
    }
}
