package org.quendor.app

/** Map a key code and Unicode scalar to a ZSCII input code. 0 means ignore. */
object ZsciiKeys {
    const val DPAD_UP = 19
    const val DPAD_DOWN = 20
    const val DPAD_LEFT = 21
    const val DPAD_RIGHT = 22
    const val DEL = 67
    const val ENTER = 66

    fun from(keyCode: Int, unicode: Int): Int {
        when (keyCode) {
            DPAD_UP -> return 129
            DPAD_DOWN -> return 130
            DPAD_LEFT -> return 131
            DPAD_RIGHT -> return 132
            DEL -> return 8
            ENTER -> return 13
        }
        if (unicode == 10 || unicode == 13) {
            return 13
        }
        if (unicode in 32..126) {
            return unicode
        }
        return 0
    }
}
