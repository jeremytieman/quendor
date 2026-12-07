package org.quendor.app

import java.io.InputStream

/** Read a story without pulling more than `max + 1` bytes into the process. */
object StoryBytes {
    sealed class Result {
        data class Ok(val data: ByteArray) : Result()

        data object TooLarge : Result()
    }

    fun readCapped(input: InputStream, max: Int): Result {
        val out = ByteArray(max)
        var total = 0
        while (total < max) {
            val n = input.read(out, total, max - total)
            if (n < 0) {
                return Result.Ok(out.copyOf(total))
            }
            total += n
        }
        val extra = input.read()
        if (extra >= 0) {
            return Result.TooLarge
        }
        return Result.Ok(out)
    }
}
