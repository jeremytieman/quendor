package org.quendor.app

import android.view.KeyEvent
import android.view.inputmethod.EditorInfo

/**
 * The on-screen keyboard stays up while a story is waiting for commands.
 * Sending a line is not a request to hide it. The player hides it with the
 * back gesture or the IME's own dismiss control, and a tap on the field
 * brings it back.
 */
object CommandInput {
    /** True means the activity handled the action and the IME must not hide. */
    fun consumesEditorAction(actionId: Int, keyCode: Int, keyAction: Int): Boolean {
        val enter = keyCode == KeyEvent.KEYCODE_ENTER && keyAction == KeyEvent.ACTION_DOWN
        return actionId == EditorInfo.IME_ACTION_SEND ||
            actionId == EditorInfo.IME_ACTION_DONE ||
            enter
    }

    fun shouldShowIme(playing: Boolean, hiddenByUser: Boolean): Boolean = playing && !hiddenByUser

    /**
     * @param wasVisible the IME was on screen before this inset pass
     * @param nowVisible the IME is on screen now
     * @return whether the player has dismissed the keyboard
     */
    fun noteImeVisibility(wasVisible: Boolean, nowVisible: Boolean, hiddenByUser: Boolean): Boolean {
        if (nowVisible) {
            return false
        }
        if (wasVisible) {
            return true
        }
        return hiddenByUser
    }
}
