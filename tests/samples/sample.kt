package sample

/** Documentation */
data class Point(val x: Int, val y: Int = 0)

fun main() {
    val text = """
        Several "lines"
    """.trimIndent()
    val points = listOf(Point(1), Point(2, 3))
    points.filter { it.x > 1 }.forEach { println("$it: ${it.y}") } // print
    when (val size = points.size) {
        0 -> println("none")
        else -> println(size)
    }
}
