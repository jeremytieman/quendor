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
}
