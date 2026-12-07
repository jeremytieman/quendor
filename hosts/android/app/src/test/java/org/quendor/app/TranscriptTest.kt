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
