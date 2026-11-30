import com.github.vertesan.solis_patch.config.SliderStops

fun main() {
    val distance = SliderStops.spaced(0.05, 20.0, 0.1)
    check(distance[0] == 0.05 && distance[1] == 0.1 && distance[2] == 0.2)
    check(distance[distance.lastIndex] == 20.0)
    check(distance.adjacent(2.497, true) == 2.5 && distance.adjacent(2.497, false) == 2.4)
    check(distance[distance.nearest(2.497)] == 2.5)
    val offsets = SliderStops.spaced(-5.0, 5.0, 0.01)
    check(offsets.lastIndex == 1000 && offsets.adjacent(-0.01, true) == 0.0)
    check(offsets.adjacent(0.0, false) == -0.01)
    val scale = SliderStops.spaced(0.5, 2.0, 0.05, listOf(0.77, 1.0, 1.5))
    check(scale.adjacent(0.75, true) == 0.77 && scale.adjacent(0.77, true) == 0.8)
    check(scale.adjacent(0.77, false) == 0.75 && scale.nearest(0.25) == 0)
    val caps = SliderStops.choices(0, 30, 60, 90, 120)
    check(caps.adjacent(33.0, false) == 30.0 && caps.adjacent(33.0, true) == 60.0)
    check(caps.adjacent(0.0, false) == 0.0 && caps.adjacent(144.0, false) == 120.0)
    val physics = SliderStops.spaced(0.0, 1.0, 0.01)
    check(physics.adjacent(0.33f.toDouble(), false) == 0.32 && physics.adjacent(0.33f.toDouble(), true) == 0.34)
    check(physics.adjacent(0.08f.toDouble(), true) == 0.09 && physics.adjacent(0.08f.toDouble(), false) == 0.07)
    check(SliderStops.spaced(0.0, 1.0, 0.05).adjacent(0.2f.toDouble(), false) == 0.15)
    println("PASS: slider endpoints, fine and coarse steps, presets and off-grid values")
}
