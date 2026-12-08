package org.quendor.app

import java.io.File
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Test

class SaveNamesTest {
    @Test
    fun addsTheQuetzalSuffix() {
        assertEquals("quendor.ifzs", SaveNames.sanitize("quendor"))
        assertEquals("mid game.ifzs", SaveNames.sanitize("  mid game  "))
    }

    @Test
    fun keepsAnExistingSuffixAndStripsDirectories() {
        assertEquals("slot.sav", SaveNames.sanitize("slot.sav"))
        assertEquals("kept.ifzs", SaveNames.sanitize("../kept.ifzs"))
    }

    @Test
    fun rejectsPathTricksAndEmptyNames() {
        assertNull(SaveNames.sanitize(""))
        assertNull(SaveNames.sanitize("."))
        assertNull(SaveNames.sanitize(".."))
        assertNull(SaveNames.sanitize("bad*name"))
        assertEquals("b.ifzs", SaveNames.sanitize("a/b"))
        assertEquals("b.ifzs", SaveNames.sanitize("a/../b"))
    }

    @Test
    fun listsOnlySaveFilesNewestFirst() {
        val dir = File.createTempFile("saves", "").apply {
            delete()
            mkdirs()
        }
        try {
            val older = File(dir, "older.ifzs").apply {
                writeBytes(byteArrayOf(1))
                setLastModified(1_000)
            }
            val newer = File(dir, "newer.sav").apply {
                writeBytes(byteArrayOf(2))
                setLastModified(2_000)
            }
            File(dir, "notes.txt").writeText("no")
            assertEquals(listOf(newer, older), SaveNames.list(dir))
        } finally {
            dir.deleteRecursively()
        }
    }
}
