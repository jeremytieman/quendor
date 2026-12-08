package org.quendor.app

import android.view.KeyEvent
import android.view.View
import android.view.inputmethod.EditorInfo
import androidx.core.view.WindowInsetsCompat

/**
 * When the soft keyboard is shown for the command line.
 *
 * Sending a command does not hide it: the editor action returns true, the
 * Send button is not focusable, and the field stays enabled. The activity
 * asks for the keyboard at game start, after a dialog or the story picker,
 * and on resume when it was still up. A back key or a real dismiss while
 * the player is in the field is what closes it.
 */
object CommandInput {
    enum class ShowWhen {
        GameStart,
        OverlayReturn,
        Resume,
        FieldTap,
    }

    data class Padding(val left: Int, val top: Int, val right: Int, val bottom: Int)

    /** True means the activity handled the action and the IME must not hide. */
    fun consumesEditorAction(actionId: Int, keyCode: Int, keyAction: Int): Boolean {
        val enter = keyCode == KeyEvent.KEYCODE_ENTER && keyAction == KeyEvent.ACTION_DOWN
        return actionId == EditorInfo.IME_ACTION_SEND ||
            actionId == EditorInfo.IME_ACTION_DONE ||
            enter
    }

    /**
     * Pad the root for the status bar, cutout, and navigation bar, and lift
     * the bottom by the keyboard when it is taller than the navigation bar.
     * targetSdk 35 draws edge-to-edge, so adjustResize does not do this.
     */
    fun contentPadding(
        barLeft: Int,
        barTop: Int,
        barRight: Int,
        barBottom: Int,
        imeBottom: Int,
    ): Padding = Padding(barLeft, barTop, barRight, maxOf(barBottom, imeBottom))

    fun applyRootInsets(view: View, insets: WindowInsetsCompat) {
        val bars = insets.getInsets(
            WindowInsetsCompat.Type.systemBars() or WindowInsetsCompat.Type.displayCutout(),
        )
        val ime = insets.getInsets(WindowInsetsCompat.Type.ime())
        val pad = contentPadding(bars.left, bars.top, bars.right, bars.bottom, ime.bottom)
        view.setPadding(pad.left, pad.top, pad.right, pad.bottom)
    }

    /**
     * A hide counts as the player closing the keyboard only while they are
     * in the command field. Backgrounding, the story picker, and dialogs
     * hide the IME too, and those must not stick.
     */
    fun isPlayerDismiss(
        wasVisible: Boolean,
        nowVisible: Boolean,
        resumed: Boolean,
        fieldFocused: Boolean,
        overlayUp: Boolean,
    ): Boolean = wasVisible && !nowVisible && resumed && fieldFocused && !overlayUp

    /**
     * Ask the system to show the keyboard. Resume does so only when it was
     * visible for the focused field. Never ask when it is already showing.
     */
    fun shouldRequestIme(
        playing: Boolean,
        hiddenByUser: Boolean,
        reason: ShowWhen,
        wasVisible: Boolean,
        currentlyVisible: Boolean,
    ): Boolean {
        if (!playing || hiddenByUser || currentlyVisible) {
            return false
        }
        return reason != ShowWhen.Resume || wasVisible
    }

    /** Persist visibility only while the command field itself has focus. */
    fun savedImeVisible(wanted: Boolean, fieldFocused: Boolean, hiddenByUser: Boolean): Boolean =
        wanted && fieldFocused && !hiddenByUser
}
