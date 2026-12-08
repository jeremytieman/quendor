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
import java.nio.file.AtomicMoveNotSupportedException
import java.nio.file.Files
import java.nio.file.StandardCopyOption
import java.util.concurrent.CompletableFuture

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

    /** Set when the player closes the keyboard. Sending a command does not. */
    private val imeHiddenByUser = MutableLiveData(false)
    val hasStory = MutableLiveData(false)

    /** Increments when a session is restored or a new story loads. Not every turn. */
    val storyStarts = MutableLiveData(0)
    val fixedPitch = MutableLiveData(false)
    val banner = MutableLiveData<String?>(null)
    val prompt = MutableLiveData<Prompt?>(null)

    private val engine = QuendorEngine()
    private val thread = HandlerThread("quendor-vm")
    private val main = Handler(Looper.getMainLooper())
    private val vm: Handler
    private val store = SessionStore(File(app.filesDir, "quendor-session"))
    private val log = TranscriptLog()
    private val savesDir = File(app.filesDir, "saves")
    private val prefs = app.getSharedPreferences("quendor", Application.MODE_PRIVATE)
    private var ready = false
    private var screenLeft = ""
    private var screenRight = ""
    private var screenFixed = false
    @Volatile private var lastSaveName = prefs.getString(PREF_SAVE, "quendor.ifzs") ?: "quendor.ifzs"
    private val promptLock = Any()
    private var pendingSave: ByteArray? = null
    private var saveFuture: CompletableFuture<Boolean>? = null
    private var restoreFuture: CompletableFuture<ByteArray?>? = null

    init {
        thread.start()
        vm = Handler(thread.looper)
        try {
            engine.create()
            engine.setDisplayCaps(statusLine = true, screenSplit = false, variablePitch = true)
            engine.setHost(object : QuendorEngine.Host {
                override fun saveQuetzal(data: ByteArray): Boolean = requestSave(data)

                override fun restoreQuetzal(): ByteArray? = requestRestore()
            })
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

    fun imeHiddenByUser(): Boolean = imeHiddenByUser.value == true

    fun setImeHiddenByUser(hidden: Boolean) {
        if (imeHiddenByUser.value != hidden) {
            imeHiddenByUser.value = hidden
        }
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

    fun savesDirectory(): File = savesDir

    fun completeSave(name: String?) {
        val future: CompletableFuture<Boolean>?
        val data: ByteArray?
        synchronized(promptLock) {
            future = saveFuture
            data = pendingSave
            saveFuture = null
            pendingSave = null
        }
        prompt.value = null
        if (future == null) {
            return
        }
        if (name == null || data == null) {
            future.complete(false)
            return
        }
        val safe = SaveNames.sanitize(name)
        if (safe == null) {
            banner.value = "That save name is not allowed."
            future.complete(false)
            return
        }
        try {
            savesDir.mkdirs()
            val dest = File(savesDir, safe)
            val tmp = File(savesDir, "$safe.tmp")
            tmp.writeBytes(data)
            try {
                try {
                    Files.move(
                        tmp.toPath(),
                        dest.toPath(),
                        StandardCopyOption.REPLACE_EXISTING,
                        StandardCopyOption.ATOMIC_MOVE,
                    )
                } catch (_: AtomicMoveNotSupportedException) {
                    Files.move(tmp.toPath(), dest.toPath(), StandardCopyOption.REPLACE_EXISTING)
                }
            } catch (_: Exception) {
                tmp.delete()
                future.complete(false)
                return
            }
            lastSaveName = safe
            prefs.edit().putString(PREF_SAVE, safe).apply()
            future.complete(true)
        } catch (_: Exception) {
            future.complete(false)
        }
    }

    fun completeRestore(name: String?) {
        val future: CompletableFuture<ByteArray?>?
        synchronized(promptLock) {
            future = restoreFuture
            restoreFuture = null
        }
        prompt.value = null
        if (future == null) {
            return
        }
        if (name == null) {
            future.complete(null)
            return
        }
        val safe = SaveNames.sanitize(name)
        val file = if (safe == null) null else File(savesDir, safe)
        if (file == null || !file.isFile) {
            future.complete(null)
            return
        }
        try {
            // Hand the bytes to the core even when they are not Quetzal.
            // A bad file fails the opcode and leaves the game running.
            future.complete(file.readBytes())
        } catch (_: Exception) {
            future.complete(null)
        }
    }

    /** Unblock a save or restore that is waiting on a dialog. */
    fun cancelPrompt() {
        val save: CompletableFuture<Boolean>?
        val restore: CompletableFuture<ByteArray?>?
        synchronized(promptLock) {
            save = saveFuture
            saveFuture = null
            pendingSave = null
            restore = restoreFuture
            restoreFuture = null
        }
        prompt.value = null
        save?.complete(false)
        restore?.complete(null)
    }

    override fun onCleared() {
        cancelPrompt()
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

    private fun requestSave(data: ByteArray): Boolean {
        val future = CompletableFuture<Boolean>()
        synchronized(promptLock) {
            pendingSave = data
            saveFuture = future
        }
        main.post {
            val waiting = synchronized(promptLock) { saveFuture === future }
            if (waiting) {
                prompt.value = Prompt.Save(lastSaveName)
            }
        }
        return try {
            future.get()
        } catch (_: Exception) {
            false
        }
    }

    private fun requestRestore(): ByteArray? {
        val names = SaveNames.list(savesDir).map { it.name }
        val future = CompletableFuture<ByteArray?>()
        synchronized(promptLock) {
            restoreFuture = future
        }
        main.post {
            val waiting = synchronized(promptLock) { restoreFuture === future }
            if (waiting) {
                prompt.value = Prompt.Restore(names)
            }
        }
        return try {
            future.get()
        } catch (_: Exception) {
            null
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
            storyStarts.value = (storyStarts.value ?: 0) + 1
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
        publish(log.append(turn.chunk).copy(replaceAll = true), turn, newStory = true)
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

    private fun publish(edit: TranscriptLog.Edit, turn: Turn, newStory: Boolean = false) {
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
            if (newStory) {
                storyStarts.value = (storyStarts.value ?: 0) + 1
            }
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

    sealed class Prompt {
        data class Save(val suggested: String) : Prompt()

        data class Restore(val names: List<String>) : Prompt()
    }

    companion object {
        const val MAX_STORY = 1024 * 1024
        private const val PREF_SAVE = "last_save"
    }
}
