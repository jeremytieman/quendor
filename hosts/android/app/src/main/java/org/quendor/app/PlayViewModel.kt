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
import java.util.concurrent.TimeUnit
import java.util.concurrent.TimeoutException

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
    val prefillText = MutableLiveData("")
    val lineTerminators = MutableLiveData<List<Int>>(emptyList())
    val keyWait = MutableLiveData(false)
    val upperMarks = MutableLiveData<List<StorySpans.Mark>>(emptyList())

    /** Set when the player closes the keyboard. Sending a command does not. */
    private val imeHiddenByUser = MutableLiveData(false)
    val hasStory = MutableLiveData(false)

    /** Increments when a session is restored or a new story loads. Not every turn. */
    val storyStarts = MutableLiveData(0)
    val fixedPitch = MutableLiveData(false)
    val storyVersion = MutableLiveData(0)
    val upperText = MutableLiveData("")
    val banner = MutableLiveData<String?>(null)
    val prompt = MutableLiveData<Prompt?>(null)
    val askCompanion = MutableLiveData(false)

    private val engine = QuendorEngine()
    private val sounds = SoundPlayer(app.cacheDir) { channel ->
        vm.post { engine.soundFinished(channel) }
    }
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
    private var keyFuture: CompletableFuture<Int>? = null
    private var lineFuture: CompletableFuture<String?>? = null
    private var awaitedLineText = ""
    private var submittedTerminator = 13
    private val spanMarks = ArrayList<StorySpans.Mark>()
    private var freshMarks = emptyList<StorySpans.Mark>()
    private var upperSnapshot = ""

    init {
        thread.start()
        vm = Handler(thread.looper)
        try {
            engine.create()
            engine.setDisplayCaps(statusLine = true, screenSplit = false, variablePitch = true)
            engine.setHost(object : QuendorEngine.Host {
                override fun saveQuetzal(data: ByteArray): Boolean = requestSave(data)

                override fun restoreQuetzal(): ByteArray? = requestRestore()

                override fun awaitKey(timeoutTenths: Int): Int = requestKey(timeoutTenths)

                override fun awaitLine(timeoutTenths: Int): Int = requestLine(timeoutTenths)

                override fun awaitedLine(): String = awaitedLineText

                override fun awaitedLineTerminator(): Int = submittedTerminator

                override fun playSound(
                    number: Int,
                    effect: Int,
                    volume: Int,
                    repeats: Int,
                    channel: Int,
                    format: Int,
                    data: ByteArray?,
                ) {
                    sounds.play(number, effect, volume, repeats, channel, format, data)
                }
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

    /** Read the document off the main thread, then start it if it is a V1–V5 story. */
    fun openDocument(uri: Uri) {
        if (!ready) {
            return
        }
        vm.post { readAndOpen(uri) }
    }

    fun hasKeyWait(): Boolean = synchronized(promptLock) { keyFuture != null }

    fun hasLineWait(): Boolean = synchronized(promptLock) { lineFuture != null }

    fun postKey(zscii: Int) {
        val future = synchronized(promptLock) { keyFuture }
        future?.complete(zscii)
    }

    fun submit(line: String) = submitTerminated(line, 13)

    fun submitTerminated(line: String, terminator: Int) {
        if (completeWait(line, terminator)) {
            return
        }
        if (!ready || inputEnabled.value != true) {
            return
        }
        inputEnabled.value = false
        banner.value = null
        vm.post {
            val echo = Transcript.echoAddition(log.text(), line)
            if (!engine.provideInputTerminated(line, terminator)) {
                val state = engine.state()
                main.post {
                    banner.value = "The story is not waiting for input."
                    inputEnabled.value = state == RunState.NEED_INPUT
                }
                return@post
            }
            val turn = collectTurn()
            val edit = if (turn.clearLower) {
                spanMarks.clear()
                log.replace(turn.chunk)
            } else {
                log.append(echo + turn.chunk)
            }
            publish(edit, turn, lead = if (turn.clearLower) 0 else echo.length)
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
        val key: CompletableFuture<Int>?
        val line: CompletableFuture<String?>?
        synchronized(promptLock) {
            key = keyFuture
            keyFuture = null
            line = lineFuture
            lineFuture = null
        }
        // 0 / null unblocks the VM thread. read_char treats 0 as EOF and stops.
        key?.complete(0)
        line?.complete(null)
    }

    override fun onCleared() {
        cancelPrompt()
        if (!ready) {
            thread.quitSafely()
            return
        }
        vm.post {
            sounds.release()
            engine.destroy()
            thread.quitSafely()
        }
    }

    private fun readAndOpen(uri: Uri) {
        val bytes = readUri(uri) ?: return
        if (StoryKind.looksLikeBlorb(bytes)) {
            openOnVm(bytes, null)
            return
        }
        if (!StoryKind.looksLikeStory(bytes)) {
            main.post { banner.value = text(R.string.story_not_zmachine) }
            return
        }
        when (val companion = findCompanion(uri)) {
            is CompanionLookup.Found -> openOnVm(bytes, companion.bytes)
            CompanionLookup.Denied -> {
                pendingStory = bytes
                openOnVm(bytes, null)
                main.post { askCompanion.value = true }
            }
            CompanionLookup.Missing -> openOnVm(bytes, null)
        }
    }

    fun pauseAudio() {
        sounds.pause()
    }

    fun resumeAudio() {
        sounds.resume()
    }

    fun openCompanion(uri: Uri) {
        val story = pendingStory
        vm.post {
            val blorb = readUri(uri) ?: return@post
            if (story == null) {
                return@post
            }
            openOnVm(story, blorb)
            pendingStory = null
        }
    }

    fun dismissCompanionPrompt() {
        askCompanion.value = false
    }

    fun skipCompanion() {
        pendingStory = null
        askCompanion.value = false
    }

    private var pendingStory: ByteArray? = null

    private fun readUri(uri: Uri): ByteArray? {
        val resolver = getApplication<Application>().contentResolver
        val size = querySize(uri)
        if (size != null && size > MAX_STORY) {
            main.post { banner.value = text(R.string.story_too_large) }
            return null
        }
        val read = try {
            resolver.openInputStream(uri)?.use { StoryBytes.readCapped(it, MAX_STORY) }
        } catch (_: Exception) {
            null
        }
        return when (read) {
            null -> {
                main.post { banner.value = text(R.string.open_failed) }
                null
            }
            StoryBytes.Result.TooLarge -> {
                main.post { banner.value = text(R.string.story_too_large) }
                null
            }
            is StoryBytes.Result.Ok -> read.data
        }
    }

    private sealed class CompanionLookup {
        data class Found(val bytes: ByteArray) : CompanionLookup()
        data object Missing : CompanionLookup()
        data object Denied : CompanionLookup()
    }

    /** SAF grants one document. A sibling URI is tried; many providers refuse it. */
    private fun findCompanion(uri: Uri): CompanionLookup {
        val name = queryName(uri) ?: return CompanionLookup.Missing
        val resolver = getApplication<Application>().contentResolver
        val docId = try {
            android.provider.DocumentsContract.getDocumentId(uri)
        } catch (_: Exception) {
            null
        } ?: return CompanionLookup.Missing
        var denied = false
        for (sibling in StoryKind.companionNames(name)) {
            val siblingId = StoryKind.siblingDocumentId(docId, sibling) ?: continue
            val siblingUri = try {
                android.provider.DocumentsContract.buildDocumentUri(uri.authority, siblingId)
            } catch (_: Exception) {
                null
            } ?: continue
            val bytes = try {
                resolver.openInputStream(siblingUri)?.use { StoryBytes.readCapped(it, MAX_STORY) }
            } catch (_: SecurityException) {
                denied = true
                null
            } catch (_: Exception) {
                null
            }
            if (bytes is StoryBytes.Result.Ok && StoryKind.looksLikeBlorb(bytes.data)) {
                return CompanionLookup.Found(bytes.data)
            }
        }
        return if (denied) CompanionLookup.Denied else CompanionLookup.Missing
    }

    private fun queryName(uri: Uri): String? {
        val resolver = getApplication<Application>().contentResolver
        resolver.query(uri, arrayOf(OpenableColumns.DISPLAY_NAME), null, null, null)?.use { cursor ->
            if (!cursor.moveToFirst()) {
                return null
            }
            val index = cursor.getColumnIndex(OpenableColumns.DISPLAY_NAME)
            if (index < 0 || cursor.isNull(index)) {
                return null
            }
            return cursor.getString(index)
        }
        return null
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
        val version = engine.storyVersion()
        if (version >= 4) {
            engine.configureV4(lines = 24, cols = 40)
        }
        screenLeft = screen?.left ?: engine.statusLeft()
        screenRight = screen?.right ?: engine.statusRight()
        screenFixed = screen?.fixed ?: engine.fixedPitch()
        upperSnapshot = screen?.upper ?: engine.upperText()
        val edit = log.replace(screen?.text ?: "")
        main.post {
            storyVersion.value = version
            upperText.value = upperSnapshot
            transcript.value = edit
            statusLeft.value = screenLeft
            statusRight.value = screenRight
            fixedPitch.value = screenFixed
            hasStory.value = true
            inputEnabled.value = state == RunState.NEED_INPUT
            lineTerminators.value = if (state == RunState.NEED_INPUT) engine.terminators().toList() else emptyList()
            banner.value = null
            storyStarts.value = (storyStarts.value ?: 0) + 1
        }
    }

    private fun openOnVm(bytes: ByteArray, blorb: ByteArray?) {
        sounds.release()
        val err = if (blorb != null) engine.loadWithBlorb(bytes, blorb) else engine.load(bytes)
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
        spanMarks.clear()
        val version = engine.storyVersion()
        if (version >= 4) {
            engine.configureV4(lines = 24, cols = 40)
        }
        val turn = collectTurn()
        publish(log.append(turn.chunk).copy(replaceAll = true), turn, newStory = true, version = version)
    }

    private fun collectTurn(): Turn {
        val state = engine.run()
        val pulled = pullScreen()
        return Turn(
            chunk = Transcript.outputChunk(
                pulled.text,
                engine.takeDiagnostics(),
                fatalOf(state),
            ),
            raw = pulled.text,
            table = pulled.table,
            left = engine.statusLeft(),
            right = engine.statusRight(),
            fixed = engine.fixedPitch(),
            input = state == RunState.NEED_INPUT,
            blob = engine.exportSession(),
            upper = pulled.upper,
            upperTable = pulled.upperTable,
            clearLower = pulled.clear,
        )
    }

    private fun fatalOf(state: Int): String {
        if (state != RunState.ERROR) {
            return ""
        }
        return engine.lastError()
    }

    private fun publish(
        edit: TranscriptLog.Edit,
        turn: Turn,
        newStory: Boolean = false,
        version: Int? = null,
        lead: Int = 0,
    ) {
        screenLeft = turn.left
        screenRight = turn.right
        screenFixed = turn.fixed
        upperSnapshot = turn.upper
        if (edit.drop > 0) {
            val shifted = StorySpans.shift(spanMarks, edit.drop)
            spanMarks.clear()
            spanMarks.addAll(shifted)
        }
        if (turn.raw.isNotEmpty() && turn.table.isNotEmpty()) {
            val origin = (edit.text.length - turn.chunk.length).coerceAtLeast(0)
            spanMarks.addAll(StorySpans.marksFor(origin, turn.raw, turn.table))
        }
        val sessionOk = turn.blob == null ||
            store.write(turn.blob, turn.left, turn.right, edit.text, turn.fixed, turn.upper)
        val prefill = if (turn.input) engine.takePrefill() else ""
        val terms = if (turn.input) engine.terminators().toList() else emptyList()
        val upper = StorySpans.marksFor(0, turn.upper, turn.upperTable)
        val marks = spanMarks.toList()
        main.post {
            if (version != null) {
                storyVersion.value = version
            }
            upperText.value = turn.upper
            freshMarks = marks
            transcript.value = edit
            statusLeft.value = turn.left
            statusRight.value = turn.right
            fixedPitch.value = turn.fixed
            hasStory.value = true
            inputEnabled.value = turn.input
            upperMarks.value = upper
            prefillText.value = prefill
            lineTerminators.value = terms
            banner.value = if (sessionOk) null else "Could not write the session."
            if (newStory) {
                storyStarts.value = (storyStarts.value ?: 0) + 1
            }
        }
    }

    fun consumeMarks(): List<StorySpans.Mark> = freshMarks

    private fun writeScreen() {
        val blob = engine.exportSession() ?: return
        if (!store.write(blob, screenLeft, screenRight, log.text(), screenFixed, upperSnapshot)) {
            main.post { banner.value = "Could not write the session." }
        }
    }

    private fun pullScreen(): Pulled {
        return Pulled(
            text = engine.takeText(),
            table = engine.takeStyleTable(),
            upper = engine.upperText(),
            upperTable = engine.upperStyleTable(),
            clear = engine.takeLowerClear(),
        )
    }

    private fun completeWait(line: String, terminator: Int): Boolean {
        val key = synchronized(promptLock) { keyFuture }
        if (key != null) {
            val zscii = if (line.isEmpty()) 13 else ZsciiKeys.fromUnicode(line.codePointAt(0))
            if (zscii != 0) {
                key.complete(zscii)
            }
            return true
        }
        val pending = synchronized(promptLock) { lineFuture }
        if (pending != null) {
            submittedTerminator = if (terminator == 10) 13 else terminator
            pending.complete(line)
            return true
        }
        return false
    }

    private fun showPulled(pulled: Pulled) {
        if (pulled.clear) {
            spanMarks.clear()
            val edit = log.replace(pulled.text)
            publish(edit, Turn(
                chunk = pulled.text,
                left = engine.statusLeft(),
                right = engine.statusRight(),
                fixed = engine.fixedPitch(),
                input = true,
                blob = null,
                raw = pulled.text,
                table = pulled.table,
                upper = pulled.upper,
                upperTable = pulled.upperTable,
                clearLower = true,
            ))
            return
        }
        if (pulled.text.isEmpty() && pulled.upper == upperSnapshot) {
            return
        }
        val edit = log.append(pulled.text)
        publish(edit, Turn(
            chunk = pulled.text,
            left = engine.statusLeft(),
            right = engine.statusRight(),
            fixed = engine.fixedPitch(),
            input = true,
            blob = null,
            raw = pulled.text,
            table = pulled.table,
            upper = pulled.upper,
            upperTable = pulled.upperTable,
        ))
    }

    private fun requestKey(timeoutTenths: Int): Int {
        val future = CompletableFuture<Int>()
        synchronized(promptLock) { keyFuture = future }
        main.post { keyWait.value = true }
        showPulled(pullScreen())
        return try {
            if (timeoutTenths > 0) {
                future.get(timeoutTenths * 100L, TimeUnit.MILLISECONDS)
            } else {
                future.get()
            }
        } catch (_: TimeoutException) {
            -1
        } catch (_: Exception) {
            0
        } finally {
            synchronized(promptLock) {
                if (keyFuture === future) {
                    keyFuture = null
                }
            }
            main.post { keyWait.value = false }
        }
    }

    private fun requestLine(timeoutTenths: Int): Int {
        showPulled(pullScreen())
        submittedTerminator = 13
        val terms = engine.terminators().toList()
        main.post { lineTerminators.value = terms }
        val future = CompletableFuture<String?>()
        synchronized(promptLock) { lineFuture = future }
        return try {
            val text = if (timeoutTenths > 0) {
                future.get(timeoutTenths * 100L, TimeUnit.MILLISECONDS)
            } else {
                future.get()
            }
            if (text == null) {
                0
            } else {
                awaitedLineText = text
                1
            }
        } catch (_: TimeoutException) {
            -1
        } catch (_: Exception) {
            0
        } finally {
            synchronized(promptLock) {
                if (lineFuture === future) {
                    lineFuture = null
                }
            }
            main.post {
                if (lineTerminators.value !== terms) {
                    return@post
                }
                lineTerminators.value = emptyList()
            }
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
        val raw: String = "",
        val table: IntArray = IntArray(0),
        val upper: String = "",
        val upperTable: IntArray = IntArray(0),
        val clearLower: Boolean = false,
    )

    private data class Pulled(
        val text: String,
        val table: IntArray,
        val upper: String,
        val upperTable: IntArray,
        val clear: Boolean,
    )

    sealed class Prompt {
        data class Save(val suggested: String) : Prompt()

        data class Restore(val names: List<String>) : Prompt()
    }

    companion object {
        const val MAX_STORY = 32 * 1024 * 1024
        private const val PREF_SAVE = "last_save"
    }
}
