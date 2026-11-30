package com.github.vertesan.solis_patch.runtime

import android.content.Context
import android.content.res.ColorStateList
import android.graphics.Typeface
import android.graphics.drawable.GradientDrawable
import android.text.TextUtils
import android.view.Gravity
import android.view.ViewGroup.LayoutParams.WRAP_CONTENT
import android.view.WindowInsets
import android.widget.FrameLayout
import android.widget.LinearLayout
import android.widget.ProgressBar
import android.widget.TextView
import androidx.core.view.isVisible
import kotlin.math.roundToInt

/** Rendered inside the game's window, where module resource IDs cannot be used. */
internal class StartupProgressView(context: Context) : LinearLayout(context) {
    private fun dp(value: Int) = (value * resources.displayMetrics.density).roundToInt()
    private var fadingOut = false

    private val title = TextView(context).apply {
        textSize = 12f
        typeface = Typeface.create("sans-serif-medium", Typeface.NORMAL)
        letterSpacing = 0.04f
        setTextColor(0xFFA8DFD8.toInt())
        includeFontPadding = false
        maxLines = 1
        ellipsize = TextUtils.TruncateAt.END
    }
    private val phase = TextView(context).apply {
        textSize = 15f
        typeface = Typeface.create("sans-serif-medium", Typeface.NORMAL)
        setTextColor(0xFFF4F8F7.toInt())
        includeFontPadding = false
        maxLines = 3
        ellipsize = TextUtils.TruncateAt.END
        maxWidth = dp(264)
    }
    private val labels = LinearLayout(context).apply {
        orientation = VERTICAL
        addView(title)
        addView(phase)
    }
    private val indicator = ProgressBar(context, null, android.R.attr.progressBarStyleSmall).apply {
        isIndeterminate = true
        indeterminateTintList = ColorStateList.valueOf(0xFFF7C66A.toInt())
    }

    init {
        orientation = HORIZONTAL
        gravity = Gravity.CENTER_VERTICAL
        elevation = dp(5).toFloat()
        background = GradientDrawable(GradientDrawable.Orientation.LEFT_RIGHT,
            intArrayOf(0xF51D363C.toInt(), 0xF516242E.toInt())).apply {
            cornerRadius = dp(20).toFloat()
            setStroke(dp(1), 0x556F999C)
        }
        setPaddingRelative(dp(10), dp(9), dp(10), dp(9))
        val badge = FrameLayout(context).apply {
            background = GradientDrawable().apply {
                shape = GradientDrawable.OVAL
                setColor(0xFF25474B.toInt())
            }
            addView(indicator, FrameLayout.LayoutParams(dp(20), dp(20), Gravity.CENTER))
        }
        addView(badge, LayoutParams(dp(34), dp(34)))
        addView(labels, LayoutParams(WRAP_CONTENT, WRAP_CONTENT).apply {
            marginStart = dp(10)
            marginEnd = dp(6)
        })
        accessibilityLiveRegion = ACCESSIBILITY_LIVE_REGION_POLITE
        isScreenReaderFocusable = true
        layoutParams = FrameLayout.LayoutParams(WRAP_CONTENT, WRAP_CONTENT, Gravity.TOP or Gravity.CENTER_HORIZONTAL).apply {
            setMargins(dp(12), dp(12), dp(12), 0)
        }
        setOnApplyWindowInsetsListener { _, insets ->
            val safe = (rootWindowInsets ?: insets).getInsets(WindowInsets.Type.systemBars() or WindowInsets.Type.displayCutout())
            val lp = layoutParams as FrameLayout.LayoutParams
            val gap = dp(12)
            val side = maxOf(safe.left, safe.right) + gap
            if (lp.leftMargin != side || lp.topMargin != safe.top + gap) {
                lp.setMargins(side, safe.top + gap, side, 0)
                layoutParams = lp
            }
            insets
        }
    }

    fun fadeOut(onFinished: () -> Unit) {
        if (fadingOut) return
        fadingOut = true
        animate().alpha(0f).setDuration(220).withEndAction(onFinished).start()
    }

    fun setLabel(label: String?) {
        if (fadingOut) {
            animate().cancel()
            fadingOut = false
            alpha = 1f
        }
        labels.isVisible = !label.isNullOrBlank()
        indicator.importantForAccessibility = if (labels.isVisible) IMPORTANT_FOR_ACCESSIBILITY_NO else IMPORTANT_FOR_ACCESSIBILITY_AUTO
        // Previously cached labels and older companions supply a single line.
        val heading = label.orEmpty().substringBefore('\n', "")
        title.isVisible = heading.isNotEmpty()
        title.text = heading
        phase.setPadding(0, if (heading.isEmpty()) 0 else dp(2), 0, 0)
        phase.text = label.orEmpty().substringAfter('\n')
    }
}
