package org.quendor.app

import android.view.KeyEvent
import android.view.View
import android.view.inputmethod.EditorInfo
import androidx.core.graphics.Insets
import androidx.core.view.WindowInsetsCompat
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner
import org.robolectric.annotation.Config

@RunWith(RobolectricTestRunner::class)
@Config(sdk = [35])
class CommandInputTest {
    @Test
    fun sendDoneAndEnterKeepTheKeyboard() {
        assertTrue(CommandInput.consumesEditorAction(EditorInfo.IME_ACTION_SEND, -1, -1))
        assertTrue(CommandInput.consumesEditorAction(EditorInfo.IME_ACTION_DONE, -1, -1))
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
        assertFalse(CommandInput.consumesEditorAction(EditorInfo.IME_ACTION_UNSPECIFIED, -1, -1))
        assertFalse(
            CommandInput.consumesEditorAction(
                EditorInfo.IME_ACTION_UNSPECIFIED,
                KeyEvent.KEYCODE_ENTER,
                KeyEvent.ACTION_UP,
            ),
        )
    }

    @Test
    fun submitDoesNotDisableOrUnfocusTheField() {
        val activity = org.robolectric.Robolectric.buildActivity(
            androidx.appcompat.app.AppCompatActivity::class.java,
        ).setup().get()
        val field = CommandEditText(activity)
        activity.setContentView(field)
        field.setText("look")
        field.isEnabled = true
        assertTrue(field.requestFocus())
        val consumed = CommandInput.consumesEditorAction(EditorInfo.IME_ACTION_SEND, -1, -1)
        assertTrue(consumed)
        field.text?.clear()
        assertTrue(field.isEnabled)
        assertTrue(field.isFocused)
        assertEquals("", field.text?.toString())
    }

    @Test
    fun backOnTheFieldIsReportedAndNotConsumed() {
        val field = CommandEditText(androidx.test.core.app.ApplicationProvider.getApplicationContext())
        var dismissed = false
        field.onPlayerBack = { dismissed = true }
        val event = KeyEvent(KeyEvent.ACTION_UP, KeyEvent.KEYCODE_BACK)
        assertFalse(field.dispatchKeyEventPreIme(event))
        assertTrue(dismissed)
    }

    @Test
    fun paddingLiftsTheRootAboveTheKeyboard() {
        val view = View(androidx.test.core.app.ApplicationProvider.getApplicationContext())
        val insets = WindowInsetsCompat.Builder()
            .setInsets(WindowInsetsCompat.Type.systemBars(), Insets.of(0, 48, 0, 24))
            .setInsets(WindowInsetsCompat.Type.ime(), Insets.of(0, 0, 0, 400))
            .build()
        CommandInput.applyRootInsets(view, insets)
        assertEquals(0, view.paddingLeft)
        assertEquals(48, view.paddingTop)
        assertEquals(0, view.paddingRight)
        assertEquals(400, view.paddingBottom)
    }

    @Test
    fun paddingKeepsTheNavigationBarWhenTheKeyboardIsClosed() {
        val pad = CommandInput.contentPadding(
            barLeft = 0,
            barTop = 40,
            barRight = 0,
            barBottom = 80,
            imeBottom = 0,
        )
        assertEquals(40, pad.top)
        assertEquals(80, pad.bottom)
    }

    @Test
    fun landscapeCutoutAndSideNavigationArePadded() {
        val pad = CommandInput.contentPadding(
            barLeft = 36,
            barTop = 24,
            barRight = 0,
            barBottom = 0,
            imeBottom = 280,
        )
        assertEquals(36, pad.left)
        assertEquals(24, pad.top)
        assertEquals(280, pad.bottom)
    }

    @Test
    fun onlyAFocusedFieldOnScreenCountsAsADismiss() {
        assertTrue(
            CommandInput.isPlayerDismiss(
                wasVisible = true,
                nowVisible = false,
                resumed = true,
                fieldFocused = true,
                overlayUp = false,
            ),
        )
        assertFalse(
            CommandInput.isPlayerDismiss(
                wasVisible = true,
                nowVisible = false,
                resumed = false,
                fieldFocused = true,
                overlayUp = false,
            ),
        )
        assertFalse(
            CommandInput.isPlayerDismiss(
                wasVisible = true,
                nowVisible = false,
                resumed = true,
                fieldFocused = false,
                overlayUp = false,
            ),
        )
        assertFalse(
            CommandInput.isPlayerDismiss(
                wasVisible = true,
                nowVisible = false,
                resumed = true,
                fieldFocused = true,
                overlayUp = true,
            ),
        )
        assertFalse(
            CommandInput.isPlayerDismiss(
                wasVisible = false,
                nowVisible = false,
                resumed = true,
                fieldFocused = true,
                overlayUp = false,
            ),
        )
    }

    @Test
    fun resumeShowsTheKeyboardOnlyWhenItWasVisible() {
        assertTrue(
            CommandInput.shouldRequestIme(
                playing = true,
                hiddenByUser = false,
                reason = CommandInput.ShowWhen.Resume,
                wasVisible = true,
                currentlyVisible = false,
            ),
        )
        assertFalse(
            CommandInput.shouldRequestIme(
                playing = true,
                hiddenByUser = false,
                reason = CommandInput.ShowWhen.Resume,
                wasVisible = false,
                currentlyVisible = false,
            ),
        )
        assertFalse(
            CommandInput.shouldRequestIme(
                playing = true,
                hiddenByUser = true,
                reason = CommandInput.ShowWhen.Resume,
                wasVisible = true,
                currentlyVisible = false,
            ),
        )
    }

    @Test
    fun gameStartAndOverlayReturnShowWhenThePlayerHasNotClosedIt() {
        assertTrue(
            CommandInput.shouldRequestIme(
                playing = true,
                hiddenByUser = false,
                reason = CommandInput.ShowWhen.GameStart,
                wasVisible = false,
                currentlyVisible = false,
            ),
        )
        assertTrue(
            CommandInput.shouldRequestIme(
                playing = true,
                hiddenByUser = false,
                reason = CommandInput.ShowWhen.OverlayReturn,
                wasVisible = false,
                currentlyVisible = false,
            ),
        )
        assertFalse(
            CommandInput.shouldRequestIme(
                playing = true,
                hiddenByUser = true,
                reason = CommandInput.ShowWhen.OverlayReturn,
                wasVisible = false,
                currentlyVisible = false,
            ),
        )
    }

    @Test
    fun anAlreadyVisibleKeyboardIsNotAskedToShowAgain() {
        assertFalse(
            CommandInput.shouldRequestIme(
                playing = true,
                hiddenByUser = false,
                reason = CommandInput.ShowWhen.FieldTap,
                wasVisible = true,
                currentlyVisible = true,
            ),
        )
    }

    @Test
    fun pickerWithoutAGameClearsThePickerHide() {
        assertFalse(CommandInput.ignoreHideAfterPicker(dialogFollows = false))
        assertTrue(CommandInput.ignoreHideAfterPicker(dialogFollows = true))
    }

    @Test
    fun aPausedDialogKeepsThePendingShow() {
        assertTrue(CommandInput.shouldStashShow(resumed = false))
        assertFalse(CommandInput.shouldStashShow(resumed = true))
    }

    @Test
    fun aDialogKeepsVisibilityWhenItTakesFocus() {
        assertTrue(
            CommandInput.savedImeVisible(
                wanted = true,
                fieldFocused = false,
                hiddenByUser = false,
                dialogHolding = true,
            ),
        )
    }

    @Test
    fun visibilityIsSavedOnlyForAFocusedField() {
        assertTrue(
            CommandInput.savedImeVisible(wanted = true, fieldFocused = true, hiddenByUser = false),
        )
        assertFalse(
            CommandInput.savedImeVisible(wanted = true, fieldFocused = false, hiddenByUser = false),
        )
        assertFalse(
            CommandInput.savedImeVisible(wanted = true, fieldFocused = true, hiddenByUser = true),
        )
        assertFalse(
            CommandInput.savedImeVisible(wanted = false, fieldFocused = true, hiddenByUser = false),
        )
    }

    @Test
    fun transcriptFollowsTheEndWhenAlreadyNearIt() {
        assertTrue(CommandInput.isTranscriptNearEnd(scrollY = 800, viewportHeight = 400, childBottom = 1200))
        assertTrue(CommandInput.isTranscriptNearEnd(scrollY = 0, viewportHeight = 400, childBottom = 500))
        assertFalse(CommandInput.isTranscriptNearEnd(scrollY = 0, viewportHeight = 400, childBottom = 2000))
    }

    @Test
    fun transcriptEndOffsetPutsTheLastLineOnScreen() {
        assertEquals(0, CommandInput.transcriptEndScrollY(childBottom = 300, viewportHeight = 400))
        assertEquals(800, CommandInput.transcriptEndScrollY(childBottom = 1200, viewportHeight = 400))
    }
}
