package org.quendor.app

/**
 * Screen text for the lower window. The text view wraps words; this only
 * inserts the newlines the story actually printed and the player's line.
 */
object Transcript {
    /** The characters a turn adds after `existing`. Does not copy `existing`. */
    fun echoAddition(existing: String, line: String): String {
        val out = StringBuilder()
        if (existing.isNotEmpty() && existing.last() != '\n' && existing.last() == '>') {
            out.append(' ')
        }
        out.append(line)
        out.append('\n')
        return out.toString()
    }

    /** Echo a submitted line the way the Linux host does after a '>' prompt. */
    fun echoCommand(existing: String, line: String): String = existing + echoAddition(existing, line)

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

    fun outputChunk(text: String, diagnostic: String, fatal: String): String {
        val body = appendOutput("", text, diagnostic, fatal)
        // A chunk that starts with '[' would stick to the previous screen line.
        if (body.startsWith("[")) {
            return "\n$body"
        }
        return body
    }
}

/**
 * Capped transcript. The activity applies [Edit.drop] and [Edit.append]
 * instead of replacing the whole view on every turn.
 */
class TranscriptLog(private val cap: Int = CAP) {
    data class Edit(
        val seq: Long,
        val text: String,
        val drop: Int,
        val append: String,
        val replaceAll: Boolean,
    )

    private val text = StringBuilder()
    private var seq = 0L

    fun text(): String = text.toString()

    fun append(chunk: String): Edit {
        if (chunk.isEmpty()) {
            return Edit(seq, text.toString(), 0, "", false)
        }
        if (chunk.length >= cap) {
            return replace(chunk)
        }
        text.append(chunk)
        var drop = 0
        if (text.length > cap) {
            drop = text.length - cap
            text.delete(0, drop)
        }
        seq += 1
        return Edit(seq, text.toString(), drop, chunk, false)
    }

    fun replace(value: String): Edit {
        val kept = if (value.length > cap) value.substring(value.length - cap) else value
        text.clear()
        text.append(kept)
        seq += 1
        return Edit(seq, text.toString(), 0, "", true)
    }

    companion object {
        const val CAP = 64 * 1024
    }
}
