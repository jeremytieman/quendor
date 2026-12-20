package org.quendor.app

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test

class StoryKindTest {
    @Test
    fun sniffsBlorbAndStory() {
        val blorb = byteArrayOf(
            'F'.code.toByte(), 'O'.code.toByte(), 'R'.code.toByte(), 'M'.code.toByte(),
            0, 0, 0, 4,
            'I'.code.toByte(), 'F'.code.toByte(), 'R'.code.toByte(), 'S'.code.toByte(),
        )
        assertTrue(StoryKind.looksLikeBlorb(blorb))
        assertFalse(StoryKind.looksLikeStory(blorb))
        assertTrue(StoryKind.looksLikeStory(byteArrayOf(5, 0, 0)))
    }

    @Test
    fun companionNamesFollowTheStem() {
        assertEquals(
            listOf("BeyondZo.blb", "BeyondZo.blorb", "BeyondZo.zblorb", "BeyondZo.zlb"),
            StoryKind.companionNames("BeyondZo.z5"),
        )
        assertEquals(
            "primary:Games/BeyondZo.blb",
            StoryKind.siblingDocumentId("primary:Games/BeyondZo.z5", "BeyondZo.blb"),
        )
    }
}
