package org.quendor.app

import java.io.ByteArrayInputStream
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Test

class StoryBytesTest {
    @Test
    fun readsAShortFile() {
        val read = StoryBytes.readCapped(ByteArrayInputStream(byteArrayOf(3, 1, 2)), 8)
        assertTrue(read is StoryBytes.Result.Ok)
        assertEquals(3, (read as StoryBytes.Result.Ok).data.size)
    }

    @Test
    fun stopsAfterOneBytePastTheCap() {
        val read = StoryBytes.readCapped(ByteArrayInputStream(ByteArray(9) { 3 }), 8)
        assertTrue(read is StoryBytes.Result.TooLarge)
    }
}
