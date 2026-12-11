package org.quendor.app

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test

class ZsciiKeysTest {
    @Test
    fun lettersArrowsAndDelete() {
        assertEquals('A'.code, ZsciiKeys.from(0, 'A'.code))
        assertEquals(13, ZsciiKeys.from(ZsciiKeys.ENTER, 0))
        assertEquals(8, ZsciiKeys.from(ZsciiKeys.DEL, 0))
        assertEquals(129, ZsciiKeys.from(ZsciiKeys.DPAD_UP, 0))
        assertEquals(131, ZsciiKeys.from(ZsciiKeys.DPAD_LEFT, 0))
        assertEquals(0, ZsciiKeys.from(0, 0))
        assertEquals(155, ZsciiKeys.fromUnicode(0x00E4))
        assertEquals(0, ZsciiKeys.fromUnicode(0x1F600))
    }
}

class StorySpansTest {
    @Test
    fun marksSkipRomanAndStopAtTheText() {
        val marks = StorySpans.marksFor(10, "Hi", intArrayOf(0, 1, 2, 1))
        assertEquals(listOf(StorySpans.Mark(11, 12, 2)), marks)
    }

    @Test
    fun shiftDropsAPrefix() {
        val shifted = StorySpans.shift(listOf(StorySpans.Mark(0, 4, 2), StorySpans.Mark(6, 8, 4)), 5)
        assertEquals(listOf(StorySpans.Mark(1, 3, 4)), shifted)
    }

    @Test
    fun version4HidesTheStatusLine() {
        assertFalse(StorySpans.statusVisible(4, true))
        assertTrue(StorySpans.statusVisible(3, true))
        assertFalse(StorySpans.statusVisible(3, false))
        assertTrue(StorySpans.upperVisible(2))
        assertFalse(StorySpans.upperVisible(0))
    }
}
