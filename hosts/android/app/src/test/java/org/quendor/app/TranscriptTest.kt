package org.quendor.app

import org.junit.Assert.assertEquals
import org.junit.Test

class TranscriptTest {
    @Test
    fun echoAddsSpaceAfterPrompt() {
        assertEquals("> open mailbox\n", Transcript.echoCommand(">", "open mailbox"))
    }

    @Test
    fun echoKeepsAPromptThatAlreadyMovedOn() {
        assertEquals("Hello\nlook\n", Transcript.echoCommand("Hello\n", "look"))
    }

    @Test
    fun logKeepsOnlyTheTail() {
        val log = TranscriptLog(cap = 8)
        val first = log.append("012345")
        assertEquals(0, first.drop)
        assertEquals("012345", first.append)
        val second = log.append("6789")
        assertEquals(2, second.drop)
        assertEquals("6789", second.append)
        assertEquals("23456789", second.text)
        assertEquals(false, second.replaceAll)
    }

    @Test
    fun diagnosticChunkStartsOnItsOwnLine() {
        assertEquals("\n[restore: bad]\n", Transcript.outputChunk("", "restore: bad", ""))
        assertEquals("Hi\n[restore: bad]\n", Transcript.outputChunk("Hi", "restore: bad", ""))
    }

    @Test
    fun outputKeepsStoryNewlinesAndBracketsDiagnostics() {
        val text = Transcript.appendOutput(
            ">",
            " You are in a field.\n",
            "restore: not a Quetzal save",
            "",
        )
        assertEquals("> You are in a field.\n[restore: not a Quetzal save]\n", text)
    }
}
