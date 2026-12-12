package org.quendor.app

import java.io.File
import java.nio.file.AtomicMoveNotSupportedException
import java.nio.file.Files
import java.nio.file.StandardCopyOption

/**
 * App-private copy of the VM session and the screen text. The story bytes
 * live inside the session image, so a process death does not need the
 * original document URI.
 */
class SessionStore(private val dir: File) {
    data class Screen(
        val left: String,
        val right: String,
        val text: String,
        val fixed: Boolean,
        val upper: String = "",
    )

    /** False leaves the previous files in place. */
    fun write(
        blob: ByteArray,
        left: String,
        right: String,
        text: String,
        fixed: Boolean,
        upper: String = "",
    ): Boolean {
        dir.mkdirs()
        if (!writeAtomic(File(dir, SESSION), blob)) {
            return false
        }
        val screen = buildString {
            append("QSCR1\n")
            append(oneLine(left)).append('\n')
            append(oneLine(right)).append('\n')
            append(if (fixed) '1' else '0').append('\n')
            append(text)
        }
        if (!writeAtomic(File(dir, SCREEN), screen.toByteArray(Charsets.UTF_8))) {
            return false
        }
        return writeAtomic(File(dir, UPPER), upper.toByteArray(Charsets.UTF_8))
    }

    fun readSession(): ByteArray? {
        val file = File(dir, SESSION)
        if (!file.isFile || file.length() == 0L) {
            return null
        }
        return file.readBytes()
    }

    fun readScreen(): Screen? {
        val file = File(dir, SCREEN)
        if (!file.isFile) {
            return null
        }
        val raw = file.readText(Charsets.UTF_8)
        if (!raw.startsWith("QSCR1\n")) {
            return null
        }
        val body = raw.substring("QSCR1\n".length)
        val leftEnd = body.indexOf('\n')
        if (leftEnd < 0) {
            return null
        }
        val rightEnd = body.indexOf('\n', leftEnd + 1)
        if (rightEnd < 0) {
            return null
        }
        val flagEnd = body.indexOf('\n', rightEnd + 1)
        if (flagEnd < 0) {
            return null
        }
        val flag = body.substring(rightEnd + 1, flagEnd)
        if (flag != "0" && flag != "1") {
            return null
        }
        val upperFile = File(dir, UPPER)
        val upper = if (upperFile.isFile) upperFile.readText(Charsets.UTF_8) else ""
        return Screen(
            left = body.substring(0, leftEnd),
            right = body.substring(leftEnd + 1, rightEnd),
            text = body.substring(flagEnd + 1),
            fixed = flag == "1",
            upper = upper,
        )
    }

    fun clear() {
        File(dir, SESSION).delete()
        File(dir, SCREEN).delete()
        File(dir, UPPER).delete()
    }

    private fun oneLine(value: String): String = value.replace('\n', ' ').replace('\r', ' ')

    private fun writeAtomic(dest: File, bytes: ByteArray): Boolean {
        val parent = dest.parentFile ?: return false
        parent.mkdirs()
        val tmp = File(parent, dest.name + ".tmp")
        try {
            tmp.writeBytes(bytes)
            try {
                Files.move(
                    tmp.toPath(),
                    dest.toPath(),
                    StandardCopyOption.REPLACE_EXISTING,
                    StandardCopyOption.ATOMIC_MOVE,
                )
            } catch (_: AtomicMoveNotSupportedException) {
                Files.move(tmp.toPath(), dest.toPath(), StandardCopyOption.REPLACE_EXISTING)
            }
        } catch (_: Exception) {
            tmp.delete()
            return false
        }
        return true
    }

    companion object {
        private const val SESSION = "session.bin"
        private const val SCREEN = "screen.txt"
        private const val UPPER = "upper.txt"
    }
}
