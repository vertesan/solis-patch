package com.github.vertesan.solis_patch.runtime

import com.github.vertesan.solis_patch.config.CameraAction
import android.view.KeyEvent
import android.view.MotionEvent
import android.view.InputDevice
import com.github.vertesan.solis_patch.SolisModule
import java.util.HashSet

object InputRouter {
    private val keys: HashSet<Int> = HashSet()
    private @Volatile var enabled: Boolean = false
    private var padX: Float = 0f
    private var padY: Float = 0f
    private var padZ: Float = 0f
    private var padYaw: Float = 0f
    private var padPitch: Float = 0f
    private var hatX: Float = 0f
    private var hatY: Float = 0f

    @Synchronized
    fun enabled(value: Boolean) {
        enabled = value
        if (!value) reset()
    }

    private fun dead(v: Float): Float {
        return if (Math.abs(v) < 0.12f) 0f else v
    }

    @Synchronized
    fun motion(e: MotionEvent): Boolean {
        if (
            !enabled ||
                !SolisModule.nativeCameraActive() ||
                !e.isFromSource(InputDevice.SOURCE_JOYSTICK)
        )
            return false
        padX = dead(e.getAxisValue(MotionEvent.AXIS_X))
        padZ = -dead(e.getAxisValue(MotionEvent.AXIS_Y))
        padYaw = dead(e.getAxisValue(MotionEvent.AXIS_Z))
        padPitch = dead(e.getAxisValue(MotionEvent.AXIS_RZ))
        padY = e.getAxisValue(MotionEvent.AXIS_RTRIGGER) - e.getAxisValue(MotionEvent.AXIS_LTRIGGER)
        val hx: Float = e.getAxisValue(MotionEvent.AXIS_HAT_X)
        val hy: Float = e.getAxisValue(MotionEvent.AXIS_HAT_Y)
        if (hx != hatX && hx != 0f) SolisModule.nativeAction((if (hx < 0) CameraAction.RESET else CameraAction.RESET_SENSITIVITY).id)
        if (hy != hatY && hy != 0f) SolisModule.nativeAction((if (hy < 0) CameraAction.TOGGLE_FEEDBACK else CameraAction.RESET).id)
        hatX = hx
        hatY = hy
        send()
        return true
    }

    @Synchronized
    fun key(e: KeyEvent): Boolean {
        if (!enabled || !SolisModule.nativeCameraActive()) {
            reset()
            return false
        }
        val key: Int = e.keyCode
        val action: CameraAction? =
            when (key) {
                KeyEvent.KEYCODE_R,
                KeyEvent.KEYCODE_DPAD_CENTER -> CameraAction.RESET
                KeyEvent.KEYCODE_F,
                KeyEvent.KEYCODE_BUTTON_SELECT -> CameraAction.CYCLE_MODE
                KeyEvent.KEYCODE_PAGE_DOWN,
                KeyEvent.KEYCODE_BUTTON_Y -> CameraAction.NEXT_PERFORMER
                KeyEvent.KEYCODE_PAGE_UP,
                KeyEvent.KEYCODE_BUTTON_X -> CameraAction.PREVIOUS_PERFORMER
                KeyEvent.KEYCODE_MOVE_HOME,
                KeyEvent.KEYCODE_BUTTON_A -> CameraAction.NEXT_BONE
                KeyEvent.KEYCODE_MOVE_END,
                KeyEvent.KEYCODE_BUTTON_B -> CameraAction.PREVIOUS_BONE
                KeyEvent.KEYCODE_V,
                KeyEvent.KEYCODE_BUTTON_START -> CameraAction.TOGGLE_SUBMODE
                KeyEvent.KEYCODE_E,
                KeyEvent.KEYCODE_BUTTON_R1 -> CameraAction.INCREASE_FOV
                KeyEvent.KEYCODE_Q,
                KeyEvent.KEYCODE_BUTTON_L1 -> CameraAction.DECREASE_FOV
                KeyEvent.KEYCODE_EQUALS -> CameraAction.INCREASE_MOVE_SPEED
                KeyEvent.KEYCODE_MINUS -> CameraAction.DECREASE_MOVE_SPEED
                KeyEvent.KEYCODE_RIGHT_BRACKET -> CameraAction.INCREASE_LOOK_SPEED
                KeyEvent.KEYCODE_LEFT_BRACKET -> CameraAction.DECREASE_LOOK_SPEED
                KeyEvent.KEYCODE_BACKSLASH -> CameraAction.RESET_SENSITIVITY
                KeyEvent.KEYCODE_T -> CameraAction.TOGGLE_FEEDBACK
                else -> null
            }
        if (action != null) {
            if (e.action == KeyEvent.ACTION_DOWN && e.repeatCount == 0)
                SolisModule.nativeAction(action.id)
            return true
        }
        val movement: Boolean =
            when (key) {
                KeyEvent.KEYCODE_W,
                KeyEvent.KEYCODE_A,
                KeyEvent.KEYCODE_S,
                KeyEvent.KEYCODE_D,
                KeyEvent.KEYCODE_SPACE,
                KeyEvent.KEYCODE_CTRL_LEFT,
                KeyEvent.KEYCODE_CTRL_RIGHT,
                KeyEvent.KEYCODE_DPAD_UP,
                KeyEvent.KEYCODE_DPAD_DOWN,
                KeyEvent.KEYCODE_DPAD_LEFT,
                KeyEvent.KEYCODE_DPAD_RIGHT -> true
                else -> false
            }
        if (!movement) return false
        if (e.action == KeyEvent.ACTION_DOWN) keys.add(key) else keys.remove(key)
        send()
        return true
    }

    private fun pressed(key: Int): Int {
        return if (keys.contains(key)) 1 else 0
    }

    private fun send() {
        SolisModule.nativeInput(
            padX + pressed(KeyEvent.KEYCODE_D) - pressed(KeyEvent.KEYCODE_A),
            padY + pressed(KeyEvent.KEYCODE_SPACE) -
                Math.max(pressed(KeyEvent.KEYCODE_CTRL_LEFT), pressed(KeyEvent.KEYCODE_CTRL_RIGHT)),
            padZ + pressed(KeyEvent.KEYCODE_W) - pressed(KeyEvent.KEYCODE_S),
            padYaw + pressed(KeyEvent.KEYCODE_DPAD_RIGHT) - pressed(KeyEvent.KEYCODE_DPAD_LEFT),
            padPitch + pressed(KeyEvent.KEYCODE_DPAD_DOWN) - pressed(KeyEvent.KEYCODE_DPAD_UP),
        )
    }

    @Synchronized
    fun reset() {
        keys.clear()
        padX = 0f
        padY = 0f
        padZ = 0f
        padYaw = 0f
        padPitch = 0f
        hatX = 0f
        hatY = 0f
        SolisModule.nativeInput(0f, 0f, 0f, 0f, 0f)
    }
}
