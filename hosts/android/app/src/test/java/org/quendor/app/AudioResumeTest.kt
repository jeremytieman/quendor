package org.quendor.app

import java.io.File
import org.junit.Assert.assertTrue
import org.junit.Test

class AudioResumeTest {
    @Test
    fun resumeAudioRunsBeforeTheOverlayReturn() {
        val source = activitySource()
        val onResume = source.substringAfter("override fun onResume()").substringBefore("override fun onPause()")
        val resumeAt = onResume.indexOf("model.resumeAudio()")
        val guardAt = onResume.indexOf("if (pickerOpen || dialog != null)")
        assertTrue("onResume must resume audio", resumeAt >= 0)
        assertTrue("the overlay guard must stay in onResume", guardAt >= 0)
        assertTrue("audio must resume even when a dialog or picker is open", resumeAt < guardAt)
    }

    private fun activitySource(): String {
        val candidates = listOf(
            File("src/main/java/org/quendor/app/PlayActivity.kt"),
            File("app/src/main/java/org/quendor/app/PlayActivity.kt"),
        )
        val file = candidates.firstOrNull { it.isFile }
            ?: error("PlayActivity.kt was not found from ${File(".").absolutePath}")
        return file.readText()
    }
}
