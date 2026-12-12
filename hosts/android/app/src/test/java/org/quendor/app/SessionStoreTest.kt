package org.quendor.app

import java.io.File
import org.junit.Assert.assertArrayEquals
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Test

class SessionStoreTest {
    @Test
    fun roundTripScreenAndSession() {
        val dir = File.createTempFile("quendor-session", "").apply {
            delete()
            mkdirs()
        }
        try {
            val store = SessionStore(dir)
            val blob = byteArrayOf(1, 2, 3, 4)
            store.write(blob, "West of House", "Score: 0/350   Moves: 1", "> look\n", false)
            assertArrayEquals(blob, store.readSession())
            val screen = store.readScreen()
            assertEquals("West of House", screen?.left)
            assertEquals("Score: 0/350   Moves: 1", screen?.right)
            assertEquals("> look\n", screen?.text)
            assertEquals(false, screen?.fixed)
            assertEquals("", screen?.upper)
            store.write(blob, "Room", "Score: 1", "text", true, "Hi")
            assertEquals("Hi", store.readScreen()?.upper)
            store.clear()
            assertNull(store.readSession())
            assertNull(store.readScreen())
        } finally {
            dir.deleteRecursively()
        }
    }

    @Test
    fun corruptScreenIsIgnored() {
        val dir = File.createTempFile("quendor-session", "").apply {
            delete()
            mkdirs()
        }
        try {
            File(dir, "screen.txt").writeText("nope")
            assertNull(SessionStore(dir).readScreen())
        } finally {
            dir.deleteRecursively()
        }
    }
}
