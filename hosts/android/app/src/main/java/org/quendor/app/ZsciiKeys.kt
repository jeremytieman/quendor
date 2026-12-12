package org.quendor.app

import android.view.KeyEvent

/** Map a key code and Unicode scalar to a ZSCII input code. 0 means ignore. */
object ZsciiKeys {
    const val DPAD_UP = 19
    const val DPAD_DOWN = 20
    const val DPAD_LEFT = 21
    const val DPAD_RIGHT = 22
    const val DEL = 67
    const val ENTER = 66

    fun functionKey(index: Int): Int = 133 + index

    fun isNavigation(zscii: Int): Boolean =
        zscii in 129..132 || zscii in 133..144

    /** Arrows, F-keys, Enter, and Escape. These are the on-screen keys for `read_char`. */
    fun isSingleKey(zscii: Int): Boolean =
        zscii == 13 || zscii == 27 || isNavigation(zscii)

    /** True when `zscii` is one of the story's expanded terminating characters. */
    fun isListedTerminator(zscii: Int, table: List<Int>): Boolean = table.contains(zscii)

    /**
     * A line read shows a button only when Version 5 lists that code in `$2E`.
     * A single-key read shows arrows, F-keys, Enter, and Escape on whatever
     * version asked for the key.
     */
    fun showNavButton(
        zscii: Int,
        version: Int,
        lineWait: Boolean,
        keyWait: Boolean,
        terminators: List<Int>,
    ): Boolean {
        if (keyWait && isSingleKey(zscii)) {
            return true
        }
        return version >= 5 && lineWait && isListedTerminator(zscii, terminators)
    }

    /** The ZSCII code a single-key button delivers. It is the key itself. */
    fun readCharZscii(button: Int): Int = button

    fun from(keyCode: Int, unicode: Int): Int {
        when (keyCode) {
            DPAD_UP -> return 129
            DPAD_DOWN -> return 130
            DPAD_LEFT -> return 131
            DPAD_RIGHT -> return 132
            DEL -> return 8
            ENTER -> return 13
            KeyEvent.KEYCODE_ESCAPE -> return 27
        }
        if (keyCode in KeyEvent.KEYCODE_F1..KeyEvent.KEYCODE_F12) {
            return functionKey(keyCode - KeyEvent.KEYCODE_F1)
        }
        if (unicode == 10 || unicode == 13) {
            return 13
        }
        if (unicode in 32..126) {
            return unicode
        }
        return fromUnicode(unicode)
    }

    fun fromUnicode(code: Int): Int {
        if (code == 10 || code == 13) {
            return 13
        }
        if (code in 32..126) {
            return code
        }
        val index = EXTRA_UNICODE.indexOf(code)
        if (index >= 0) {
            return 155 + index
        }
        return 0
    }

    // Standards Document Table 1, ZSCII 155..223. Same order as zscii_utf8.hpp.
    private val EXTRA_UNICODE = intArrayOf(
        0x00E4, 0x00F6, 0x00FC, 0x00C4, 0x00D6, 0x00DC, 0x00DF, 0x00BB, 0x00AB, 0x00EB,
        0x00EF, 0x00FF, 0x00CB, 0x00CF, 0x00E1, 0x00E9, 0x00ED, 0x00F3, 0x00FA, 0x00FD,
        0x00C1, 0x00C9, 0x00CD, 0x00D3, 0x00DA, 0x00DD, 0x00E0, 0x00E8, 0x00EC, 0x00F2,
        0x00F9, 0x00C0, 0x00C8, 0x00CC, 0x00D2, 0x00D9, 0x00E2, 0x00EA, 0x00EE, 0x00F4,
        0x00FB, 0x00C2, 0x00CA, 0x00CE, 0x00D4, 0x00DB, 0x00E5, 0x00C5, 0x00F8, 0x00D8,
        0x00E3, 0x00F1, 0x00F5, 0x00C3, 0x00D1, 0x00D5, 0x00E6, 0x00C6, 0x00E7, 0x00C7,
        0x00FE, 0x00F0, 0x00DE, 0x00D0, 0x00A3, 0x0153, 0x0152, 0x00A1, 0x00BF,
    )
}
