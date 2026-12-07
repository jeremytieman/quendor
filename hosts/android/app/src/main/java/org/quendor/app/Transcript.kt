package org.quendor.app

/**
 * Screen text for the lower window. The text view wraps words; this only
 * inserts the newlines the story actually printed and the player's line.
 */
object Transcript {
    /** Echo a submitted line the way the Linux host does after a '>' prompt. */
    fun echoCommand(existing: String, line: String): String {
        val out = StringBuilder(existing)
        if (out.isNotEmpty() && out.last() != '\n' && out.last() == '>') {
            out.append(' ')
        }
        out.append(line)
        out.append('\n')
        return out.toString()
    }

    fun appendOutput(existing: String, text: String, diagnostic: String, fatal: String): String {
        val out = StringBuilder(existing)
        out.append(text)
        if (diagnostic.isNotEmpty()) {
            for (line in diagnostic.split('\n')) {
                if (out.isNotEmpty() && out.last() != '\n') {
                    out.append('\n')
                }
                out.append('[').append(line).append("]\n")
            }
        }
        if (fatal.isNotEmpty()) {
            if (out.isNotEmpty() && out.last() != '\n') {
                out.append('\n')
            }
            out.append("[fatal] ").append(fatal).append('\n')
        }
        return out.toString()
    }
}
