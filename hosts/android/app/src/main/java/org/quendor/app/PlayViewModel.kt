package org.quendor.app

import android.app.Application
import android.os.Handler
import android.os.HandlerThread
import android.os.Looper
import androidx.lifecycle.AndroidViewModel
import androidx.lifecycle.MutableLiveData
import java.io.File

/**
 * Owns the Z-machine thread. The activity rebinds after rotation.
 * Process death reloads the session file written after each turn.
 */
class PlayViewModel(app: Application) : AndroidViewModel(app) {
    val transcript = MutableLiveData("")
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
    private var ready = false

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

    fun openStory(bytes: ByteArray) {
        if (!ready) {
            return
        }
        if (bytes.size > MAX_STORY) {
            banner.value = "That file is too large to be a story."
            return
        }
        inputEnabled.value = false
        banner.value = null
        vm.post { openOnVm(bytes) }
    }

    fun submit(line: String) {
        if (!ready || inputEnabled.value != true) {
            return
        }
        inputEnabled.value = false
        banner.value = null
        transcript.value = Transcript.echoCommand(transcript.value ?: "", line)
        vm.post {
            if (!engine.provideInput(line)) {
                val state = engine.state()
                main.post {
                    banner.value = "The story is not waiting for input."
                    inputEnabled.value = state == RunState.NEED_INPUT
                }
                return@post
            }
            pump()
        }
    }

    /** Called from onStop. Queued behind any turn already running. */
    fun persist() {
        if (!ready || hasStory.value != true) {
            return
        }
        vm.post {
            val blob = engine.exportSession() ?: return@post
            main.post {
                store.write(
                    blob,
                    statusLeft.value ?: "",
                    statusRight.value ?: "",
                    transcript.value ?: "",
                    fixedPitch.value ?: false,
                )
            }
        }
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
        val left = screen?.left ?: engine.statusLeft()
        val right = screen?.right ?: engine.statusRight()
        val fixed = screen?.fixed ?: engine.fixedPitch()
        main.post {
            transcript.value = screen?.text ?: ""
            statusLeft.value = left
            statusRight.value = right
            fixedPitch.value = fixed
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
        main.post {
            transcript.value = ""
            statusLeft.value = ""
            statusRight.value = ""
            fixedPitch.value = false
            hasStory.value = true
            inputEnabled.value = false
            banner.value = null
        }
        pump()
    }

    private fun pump() {
        val state = engine.run()
        val text = engine.takeText()
        val diagnostic = engine.takeDiagnostics()
        val left = engine.statusLeft()
        val right = engine.statusRight()
        val fatal = if (state == RunState.ERROR) engine.lastError() else ""
        val fixed = engine.fixedPitch()
        val blob = engine.exportSession()
        main.post {
            val merged = Transcript.appendOutput(transcript.value ?: "", text, diagnostic, fatal)
            transcript.value = merged
            statusLeft.value = left
            statusRight.value = right
            fixedPitch.value = fixed
            hasStory.value = true
            inputEnabled.value = state == RunState.NEED_INPUT
            if (blob != null) {
                store.write(blob, left, right, merged, fixed)
            }
        }
    }

    companion object {
        private const val MAX_STORY = 1024 * 1024
    }
}
