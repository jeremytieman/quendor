package org.quendor.app

/** Style runs over a transcript. Style bits: 1 reverse, 2 bold, 4 italic, 8 fixed. */
object StorySpans {
    data class Mark(val start: Int, val end: Int, val style: Int)

    fun marksFor(base: Int, text: String, table: IntArray): List<Mark> {
        val out = ArrayList<Mark>()
        var pos = 0
        var i = 0
        while (i + 1 < table.size && pos < text.length) {
            val style = table[i]
            val len = table[i + 1].coerceAtLeast(0)
            val end = (pos + len).coerceAtMost(text.length)
            if (style != 0 && end > pos) {
                out.add(Mark(base + pos, base + end, style))
            }
            pos = end
            i += 2
        }
        return out
    }

    fun shift(marks: List<Mark>, drop: Int): List<Mark> {
        if (drop <= 0) {
            return marks
        }
        val out = ArrayList<Mark>(marks.size)
        for (mark in marks) {
            val end = mark.end - drop
            if (end <= 0 || mark.style == 0) {
                continue
            }
            val start = (mark.start - drop).coerceAtLeast(0)
            if (end > start) {
                out.add(Mark(start, end, mark.style))
            }
        }
        return out
    }

    fun statusVisible(version: Int, hasText: Boolean): Boolean = version < 4 && hasText

    fun upperVisible(lines: Int): Boolean = lines > 0

    fun foreground(style: Int): Int = (style ushr 16) and 0xFF

    fun background(style: Int): Int = (style ushr 24) and 0xFF

    /** Header default white. A span would only repaint the existing theme. */
    fun paintsForeground(colour: Int): Boolean = argb(colour) != 0 && colour != 9

    /** Header default black. A span would only repaint the existing theme. */
    fun paintsBackground(colour: Int): Boolean = argb(colour) != 0 && colour != 2

    /** Z-machine colours 2–9 as opaque ARGB, or 0 when the code is not a standard colour. */
    fun argb(colour: Int): Int = when (colour) {
        2 -> 0xFF1A1814.toInt()
        3 -> 0xFFB94A48.toInt()
        4 -> 0xFF3D8B5A.toInt()
        5 -> 0xFFC6A43A.toInt()
        6 -> 0xFF3D6FBF.toInt()
        7 -> 0xFF8A4A8A.toInt()
        8 -> 0xFF3A8A8A.toInt()
        9 -> 0xFFE8E2D4.toInt()
        else -> 0
    }
}
