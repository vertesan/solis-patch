package com.github.vertesan.solis_patch.config

import java.math.BigDecimal
import kotlin.math.ceil
import kotlin.math.floor

/** Ordered drag positions; stored settings and exact entry use the setting's full numeric range. */
class SliderStops private constructor(private val values: List<Double>) {
    val lastIndex get() = values.lastIndex
    operator fun get(index: Int) = values[index]

    fun nearest(value: Double): Int {
        val found = values.binarySearch(value)
        if (found >= 0) return found
        val upper = -found - 1
        if (upper == 0) return 0
        if (upper == values.size) return lastIndex
        return if (value - values[upper - 1] < values[upper] - value) upper - 1 else upper
    }

    /** Off-grid values advance to the very next stop in the requested direction. */
    fun adjacent(value: Double, increase: Boolean): Double {
        val index = nearest(value)
        val stop = values[index]
        // Old Float defaults can be a fraction of one Float ULP away from their decimal stop.
        val onStop = stop.toFloat() == value.toFloat()
        val next = when {
            increase && (onStop || stop < value) -> index + 1
            !increase && (onStop || stop > value) -> index - 1
            else -> index
        }
        return values.getOrNull(next) ?: value
    }

    companion object {
        fun choices(vararg stops: Int) = SliderStops(stops.distinct().sorted().map(Int::toDouble))

        fun spaced(min: Double, max: Double, step: Double, extra: List<Double> = emptyList()): SliderStops {
            require(min < max && step > 0 && extra.all { it in min..max })
            val increment = BigDecimal.valueOf(step)
            val grid = (ceil(min / step).toInt()..floor(max / step).toInt()).map {
                increment.multiply(BigDecimal.valueOf(it.toLong())).toDouble()
            }
            return SliderStops((grid + min + max + extra).distinct().sorted())
        }
    }
}
