package org.quendor.app

import android.view.View
import android.widget.ScrollView
import androidx.appcompat.app.AppCompatActivity
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test
import org.junit.runner.RunWith
import org.quendor.app.databinding.ActivityPlayBinding
import org.robolectric.Robolectric
import org.robolectric.RobolectricTestRunner
import org.robolectric.annotation.Config
import java.io.File

@RunWith(RobolectricTestRunner::class)
@Config(sdk = [35])
class CommandFocusTest {
    @Test
    fun fullScrollMovesFocusOffTheCommandField() {
        val play = inflatePlayScreen()
        assertTrue(play.command.requestFocus())
        play.storyScroll.fullScroll(View.FOCUS_DOWN)
        assertFalse(
            "ScrollView.fullScroll is the platform path that drops command focus",
            play.command.hasFocus(),
        )
    }

    @Test
    fun followingTheTranscriptKeepsCommandFocusAndTyping() {
        val play = inflatePlayScreen()
        play.command.setText("look")
        assertTrue(play.command.requestFocus())
        play.command.setSelection(play.command.text?.length ?: 0)

        CommandInput.scrollTranscriptToEnd(play.storyScroll)

        assertTrue(play.command.hasFocus())
        assertFalse(play.story.hasFocus())
        assertFalse(play.storyScroll.hasFocus())
        play.command.append(" mailbox")
        assertEquals("look mailbox", play.command.text?.toString())
        assertTrue(
            "the transcript should still land on the latest line",
            play.storyScroll.scrollY >= CommandInput.transcriptEndScrollY(
                play.story.bottom,
                play.storyScroll.height,
            ) || play.story.bottom <= play.storyScroll.height,
        )
    }

    @Test
    fun keyboardLiftScrollDoesNotHideTheInputBar() {
        val play = inflatePlayScreen()
        assertTrue(play.command.requestFocus())
        play.inputBar.visibility = View.VISIBLE
        CommandInput.scrollTranscriptToEnd(play.storyScroll)
        assertEquals(View.VISIBLE, play.inputBar.visibility)
        assertTrue(play.command.hasFocus())
        assertTrue(play.command.isEnabled)
    }

    @Test
    fun playScreenDoesNotUseFocusMovingFullScroll() {
        val source = activitySource()
        assertFalse(
            "PlayActivity must not call ScrollView.fullScroll; it reassigns focus",
            source.contains("fullScroll"),
        )
        val scroll = source.substringAfter("private fun scrollIfNearEnd()").substringBefore("companion object")
        assertTrue(scroll.contains("CommandInput.scrollTranscriptToEnd"))
        assertTrue(scroll.contains("CommandInput.isTranscriptNearEnd"))
    }

    @Test
    fun navKeysDoNotTakeFocusFromTheCommandField() {
        val source = activitySource()
        val install = source.substringAfter("private fun installNavKeys()").substringBefore("private fun updateNavVisibility()")
        assertTrue(install.contains("button.isFocusable = false"))
        assertTrue(install.contains("button.isFocusableInTouchMode = false"))
        val layout = layoutSource()
        assertTrue(layout.contains("android:id=\"@+id/send\""))
        assertTrue(layout.contains("android:focusable=\"false\""))
        val storyScroll = layout.substringAfter("android:id=\"@+id/storyScroll\"").substringBefore("android:id=\"@+id/story\"")
        assertTrue(storyScroll.contains("android:focusable=\"false\""))
        val navScroll = layout.substringAfter("android:id=\"@+id/navScroll\"").substringBefore("android:id=\"@+id/navKeys\"")
        assertTrue(navScroll.contains("android:focusable=\"false\""))
    }

    private fun inflatePlayScreen(): PlayScreen {
        val activity = Robolectric.buildActivity(AppCompatActivity::class.java).setup().get()
        activity.setTheme(R.style.Theme_Quendor)
        val binding = ActivityPlayBinding.inflate(activity.layoutInflater)
        activity.setContentView(binding.root)
        binding.storyScroll.visibility = View.VISIBLE
        binding.inputBar.visibility = View.VISIBLE
        binding.emptyState.visibility = View.GONE
        binding.story.setTextIsSelectable(true)
        binding.story.text = (1..80).joinToString("\n") { "The transcript line $it is long enough to scroll." }
        layout(binding.root)
        return PlayScreen(binding)
    }

    private fun layout(root: View, width: Int = 1080, height: Int = 1600) {
        root.measure(
            View.MeasureSpec.makeMeasureSpec(width, View.MeasureSpec.EXACTLY),
            View.MeasureSpec.makeMeasureSpec(height, View.MeasureSpec.EXACTLY),
        )
        root.layout(0, 0, width, height)
    }

    private fun activitySource(): String = readHostFile("src/main/java/org/quendor/app/PlayActivity.kt")

    private fun layoutSource(): String = readHostFile("src/main/res/layout/activity_play.xml")

    private fun readHostFile(relative: String): String {
        val candidates = listOf(
            File(relative),
            File("app/$relative"),
        )
        val file = candidates.firstOrNull { it.isFile }
            ?: error("$relative was not found from ${File(".").absolutePath}")
        return file.readText()
    }

    private class PlayScreen(binding: ActivityPlayBinding) {
        val storyScroll: ScrollView = binding.storyScroll
        val story = binding.story
        val command = binding.command
        val inputBar = binding.inputBar
    }
}
