package org.quendor.app

import android.app.Application
import android.net.Uri
import android.os.Handler
import android.os.HandlerThread
import android.os.Looper
import android.provider.OpenableColumns
import androidx.lifecycle.AndroidViewModel
import androidx.lifecycle.MutableLiveData
import java.io.File

/**
 * Owns the Z-machine thread. The activity rebinds after rotation.
 * Process death reloads the session file written after each turn.
 * Story reads and session writes stay on that thread.
 */
class PlayViewModel(app: Application) : AndroidViewModel(app) {
    val transcript = MutableLiveData<TranscriptLog.Edit>()
    val statusLeft = MutableLiveData("")
    val statusRight = MutableLiveData("")
    val inputEnabled = MutableLiveData(false)
    val hasStory = MutableLiveData(false)
    val fixedPitch = MutableLiveData(false)
    val banner = MutableLiveData<String?>(null)

    private val engine = QuendorEngine()
    private val thread = HandlerThread("quendor-vm")
    private val main = Handler(Looper.getMainLooper())
    private val vm: Handler
    private val store = SessionStore(File(app.filesDir, "quendor-session"))
    private val log = TranscriptLog()
    private var ready = false
    private var screenLeft = ""
    private var screenRight = ""
    private var screenFixed = false

    init {
        thread.start()
        vm = Handler(thread.looper)
        try {
            engine.create()
            engine.setDisplayCaps(statusLine = true, screenSplit = false, variablePitch = true)
            ready = true
        } catch (error: Throwable) {
            banner.value = error.message ?: error.javaClass.simpleName
        }
        if (ready) {
            vm.post { resumeIfPresent() }
        }
    }

    fun showBanner(message: String?) {
        banner.value = message
    }

    /** Read the document off the main thread, then start it if it is a V1–V3 story. */
    fun openDocument(uri: Uri) {
        if (!ready) {
            return
        }
        vm.post { readAndOpen(uri) }
    }

    fun submit(line: String) {
        if (!ready || inputEnabled.value != true) {
            return
        }
        inputEnabled.value = false
        banner.value = null
        vm.post {
            val echo = Transcript.echoAddition(log.text(), line)
            if (!engine.provideInput(line)) {
                val state = engine.state()
                main.post {
                    banner.value = "The story is not waiting for input."
                    inputEnabled.value = state == RunState.NEED_INPUT
                }
                return@post
            }
            val turn = collectTurn()
            publish(log.append(echo + turn.chunk), turn)
        }
    }

    /** Called from onStop. Queued behind any turn already running. */
    fun persist() {
        if (!ready || hasStory.value != true) {
            return
        }
        vm.post { writeScreen() }
    }

    override fun onCleared() {
        if (!ready) {
            thread.quitSafely()
            return
        }
        vm.post {
            engine.destroy()
            thread.quitSafely()
        }
    }

    private fun readAndOpen(uri: Uri) {
        val resolver = getApplication<Application>().contentResolver
        val size = querySize(uri)
        if (size != null && size > MAX_STORY) {
            main.post { banner.value = text(R.string.story_too_large) }
            return
        }
        val read = try {
            resolver.openInputStream(uri)?.use { StoryBytes.readCapped(it, MAX_STORY) }
        } catch (_: Exception) {
            null
        }
        when (read) {
            null -> main.post { banner.value = text(R.string.open_failed) }
            StoryBytes.Result.TooLarge -> main.post { banner.value = text(R.string.story_too_large) }
            is StoryBytes.Result.Ok -> openIfV3(read.data)
        }
    }

    private fun openIfV3(bytes: ByteArray) {
        if (bytes.isEmpty()) {
            main.post { banner.value = text(R.string.story_not_zmachine) }
            return
        }
        val version = bytes[0].toInt() and 0xFF
        if (!QuendorEngine.storyVersionAccepted(version)) {
            val message = if (version in 4..8) {
                text(R.string.story_version, version)
            } else {
                text(R.string.story_not_zmachine)
            }
            main.post { banner.value = message }
            return
        }
        openOnVm(bytes)
    }

    private fun querySize(uri: Uri): Long? {
        val resolver = getApplication<Application>().contentResolver
        resolver.query(uri, arrayOf(OpenableColumns.SIZE), null, null, null)?.use { cursor ->
            if (!cursor.moveToFirst()) {
                return null
            }
            val index = cursor.getColumnIndex(OpenableColumns.SIZE)
            if (index < 0 || cursor.isNull(index)) {
                return null
            }
            return cursor.getLong(index)
        }
        return null
    }

    private fun resumeIfPresent() {
        val blob = store.readSession()
        if (blob == null) {
            main.post { hasStory.value = false }
            return
        }
        val err = engine.importSession(blob)
        if (err != null) {
            store.clear()
            main.post {
                hasStory.value = false
                inputEnabled.value = false
                banner.value = err
            }
            return
        }
        val screen = store.readScreen()
        val state = engine.state()
        screenLeft = screen?.left ?: engine.statusLeft()
        screenRight = screen?.right ?: engine.statusRight()
        screenFixed = screen?.fixed ?: engine.fixedPitch()
        val edit = log.replace(screen?.text ?: "")
        main.post {
            transcript.value = edit
            statusLeft.value = screenLeft
            statusRight.value = screenRight
            fixedPitch.value = screenFixed
            hasStory.value = true
            inputEnabled.value = state == RunState.NEED_INPUT
            banner.value = null
        }
    }

    private fun openOnVm(bytes: ByteArray) {
        val err = engine.load(bytes)
        if (err != null) {
            val previous = store.readSession()
            val restored = previous != null && engine.importSession(previous) == null
            val state = if (restored) engine.state() else RunState.ERROR
            main.post {
                banner.value = err
                if (restored) {
                    inputEnabled.value = state == RunState.NEED_INPUT
                } else {
                    hasStory.value = false
                    inputEnabled.value = false
                }
            }
            return
        }
        log.replace("")
        val turn = collectTurn()
        publish(log.append(turn.chunk).copy(replaceAll = true), turn)
    }

    private fun collectTurn(): Turn {
        val state = engine.run()
        return Turn(
            chunk = Transcript.outputChunk(
                engine.takeText(),
                engine.takeDiagnostics(),
                fatalOf(state),
            ),
            left = engine.statusLeft(),
            right = engine.statusRight(),
            fixed = engine.fixedPitch(),
            input = state == RunState.NEED_INPUT,
            blob = engine.exportSession(),
        )
    }

    private fun fatalOf(state: Int): String {
        if (state != RunState.ERROR) {
            return ""
        }
        return engine.lastError()
    }

    private fun publish(edit: TranscriptLog.Edit, turn: Turn) {
        screenLeft = turn.left
        screenRight = turn.right
        screenFixed = turn.fixed
        val sessionOk = turn.blob == null ||
            store.write(turn.blob, turn.left, turn.right, edit.text, turn.fixed)
        main.post {
            transcript.value = edit
            statusLeft.value = turn.left
            statusRight.value = turn.right
            fixedPitch.value = turn.fixed
            hasStory.value = true
            inputEnabled.value = turn.input
            banner.value = if (sessionOk) null else "Could not write the session."
        }
    }

    private fun writeScreen() {
        val blob = engine.exportSession() ?: return
        if (!store.write(blob, screenLeft, screenRight, log.text(), screenFixed)) {
            main.post { banner.value = "Could not write the session." }
        }
    }

    private fun text(id: Int, vararg args: Any): String {
        return getApplication<Application>().getString(id, *args)
    }

    private data class Turn(
        val chunk: String,
        val left: String,
        val right: String,
        val fixed: Boolean,
        val input: Boolean,
        val blob: ByteArray?,
    )

    companion object {
        const val MAX_STORY = 1024 * 1024
    }
}
