package org.quendor.app

import android.view.KeyEvent
import android.view.inputmethod.EditorInfo
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test

class CommandInputTest {
    @Test
    fun sendDoneAndEnterKeepTheKeyboard() {
        assertTrue(
            CommandInput.consumesEditorAction(EditorInfo.IME_ACTION_SEND, -1, -1),
        )
        assertTrue(
            CommandInput.consumesEditorAction(EditorInfo.IME_ACTION_DONE, -1, -1),
        )
        assertTrue(
            CommandInput.consumesEditorAction(
                EditorInfo.IME_ACTION_UNSPECIFIED,
                KeyEvent.KEYCODE_ENTER,
                KeyEvent.ACTION_DOWN,
            ),
        )
    }

    @Test
    fun otherEditorActionsAreNotConsumed() {
        assertFalse(
            CommandInput.consumesEditorAction(EditorInfo.IME_ACTION_UNSPECIFIED, -1, -1),
        )
        assertFalse(
            CommandInput.consumesEditorAction(
                EditorInfo.IME_ACTION_UNSPECIFIED,
                KeyEvent.KEYCODE_ENTER,
                KeyEvent.ACTION_UP,
            ),
        )
    }

    @Test
    fun keyboardStaysClosedAfterThePlayerDismissesIt() {
        assertTrue(CommandInput.shouldShowIme(playing = true, hiddenByUser = false))
        val hidden = CommandInput.noteImeVisibility(
            wasVisible = true,
            nowVisible = false,
            hiddenByUser = false,
        )
        assertTrue(hidden)
        assertFalse(CommandInput.shouldShowIme(playing = true, hiddenByUser = hidden))
        val shownAgain = CommandInput.noteImeVisibility(
            wasVisible = false,
            nowVisible = true,
            hiddenByUser = true,
        )
        assertFalse(shownAgain)
        assertTrue(CommandInput.shouldShowIme(playing = true, hiddenByUser = shownAgain))
    }

    @Test
    fun anUnshownKeyboardIsNotTreatedAsADismiss() {
        assertFalse(
            CommandInput.noteImeVisibility(
                wasVisible = false,
                nowVisible = false,
                hiddenByUser = false,
            ),
        )
    }

    @Test
    fun keyboardStaysDownWhenNoStoryIsPlaying() {
        assertFalse(CommandInput.shouldShowIme(playing = false, hiddenByUser = false))
    }
}
