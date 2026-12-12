package org.quendor.app

import android.view.KeyEvent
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
        assertEquals(133, ZsciiKeys.from(KeyEvent.KEYCODE_F1, 0))
        assertEquals(144, ZsciiKeys.from(KeyEvent.KEYCODE_F12, 0))
        assertTrue(ZsciiKeys.isNavigation(129))
        assertTrue(ZsciiKeys.isNavigation(144))
        assertFalse(ZsciiKeys.isNavigation(13))
        assertTrue(ZsciiKeys.isListedTerminator(129, listOf(129, 133)))
        assertFalse(ZsciiKeys.isListedTerminator(130, listOf(129, 133)))
        assertEquals(27, ZsciiKeys.from(KeyEvent.KEYCODE_ESCAPE, 0))
        assertFalse(StorySpans.paintsForeground(9))
        assertTrue(StorySpans.paintsForeground(6))
        assertFalse(StorySpans.paintsBackground(2))
        assertTrue(StorySpans.paintsBackground(4))
        assertEquals(0xFF3D6FBF.toInt(), StorySpans.argb(6))
        assertEquals(6, StorySpans.foreground(2 or (6 shl 16) or (2 shl 24)))
        assertEquals(2, StorySpans.background(2 or (6 shl 16) or (2 shl 24)))
    }
}

class NavKeyRowTest {
    @Test
    fun readCharShowsArrowsFunctionKeysEnterAndEscape() {
        for (code in listOf(129, 130, 131, 132, 133, 144, 13, 27)) {
            assertTrue(ZsciiKeys.showNavButton(code, 5, lineWait = false, keyWait = true, terminators = emptyList()))
            assertTrue(ZsciiKeys.showNavButton(code, 4, lineWait = false, keyWait = true, terminators = emptyList()))
            assertEquals(code, ZsciiKeys.readCharZscii(code))
        }
        assertFalse(ZsciiKeys.showNavButton(32, 5, lineWait = false, keyWait = true, terminators = listOf(32)))
        assertFalse(ZsciiKeys.showNavButton(155, 5, lineWait = false, keyWait = true, terminators = emptyList()))
    }

    @Test
    fun areadShowsOnlyListedTerminators() {
        val terms = listOf(129, 133)
        assertTrue(ZsciiKeys.showNavButton(129, 5, lineWait = true, keyWait = false, terminators = terms))
        assertTrue(ZsciiKeys.showNavButton(133, 5, lineWait = true, keyWait = false, terminators = terms))
        assertFalse(ZsciiKeys.showNavButton(130, 5, lineWait = true, keyWait = false, terminators = terms))
        assertFalse(ZsciiKeys.showNavButton(27, 5, lineWait = true, keyWait = false, terminators = terms))
        assertFalse(ZsciiKeys.showNavButton(13, 5, lineWait = true, keyWait = false, terminators = terms))
        assertFalse(ZsciiKeys.showNavButton(129, 5, lineWait = true, keyWait = false, terminators = emptyList()))
        assertFalse(ZsciiKeys.showNavButton(129, 4, lineWait = true, keyWait = false, terminators = terms))
    }

    @Test
    fun keyWaitWinsOverAnEmptyLineTerminatorList() {
        assertTrue(ZsciiKeys.showNavButton(132, 5, lineWait = true, keyWait = true, terminators = emptyList()))
        assertEquals(132, ZsciiKeys.readCharZscii(132))
        assertEquals(144, ZsciiKeys.readCharZscii(ZsciiKeys.functionKey(11)))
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
