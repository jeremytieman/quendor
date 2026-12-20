package org.quendor.app

import androidx.annotation.Keep

/**
 * JNI front for one quendor::Vm plus the Android HostPort.
 * Call it from a single worker thread. Save and restore callbacks run on
 * that same thread, inside nativeRun, and must not call back into the engine.
 */
class QuendorEngine {
    interface Host {
        fun saveQuetzal(data: ByteArray): Boolean

        /** Null means the player cancelled or the file could not be read. */
        fun restoreQuetzal(): ByteArray?

        /**
         * ZSCII key, or -1 when [timeoutTenths] elapses.
         * 0 means the wait was cancelled.
         */
        fun awaitKey(timeoutTenths: Int): Int

        /**
         * 1 and the text from [awaitedLine] when the player sent a line,
         * -1 on timeout, 0 when the wait was cancelled.
         */
        fun awaitLine(timeoutTenths: Int): Int

        fun awaitedLine(): String

        /** ZSCII code that ended the timed line. 13 is Enter. */
        fun awaitedLineTerminator(): Int = 13

        fun playSound(
            number: Int,
            effect: Int,
            volume: Int,
            repeats: Int,
            channel: Int,
            format: Int,
            data: ByteArray?,
        ) {
        }
    }

    private var handle: Long = 0
    private var host: Host? = null

    fun create() {
        if (handle == 0L) {
            handle = nativeCreate()
            if (handle == 0L) {
                throw IllegalStateException("could not create the Z-machine")
            }
        }
    }

    fun destroy() {
        val current = handle
        handle = 0L
        if (current != 0L) {
            nativeDestroy(current)
        }
    }

    fun setHost(host: Host?) {
        this.host = host
    }

    /** Null when the story loaded. */
    fun load(story: ByteArray): String? = nativeLoad(handle, story)

    /** Null when the story and companion Blorb loaded. */
    fun loadWithBlorb(story: ByteArray, blorb: ByteArray): String? =
        nativeLoadWithBlorb(handle, story, blorb)

    fun soundFinished(channel: Int) = nativeSoundFinished(handle, channel)

    fun run(): Int = nativeRun(handle)

    fun provideInput(line: String): Boolean = nativeProvideInput(handle, line)

    fun provideInputTerminated(line: String, terminator: Int): Boolean =
        nativeProvideInputTerminated(handle, line, terminator)

    fun takePrefill(): String = nativeTakePrefill(handle) ?: ""

    /** Expanded `$2E` table for the read in progress. 255 is already expanded. */
    fun terminators(): IntArray = nativeTerminators(handle) ?: IntArray(0)

    fun takeText(): String = nativeTakeText(handle)

    /** Style, byte length, style, byte length… for the text just taken. */
    fun takeStyleTable(): IntArray = nativeTakeStyleTable(handle) ?: IntArray(0)

    fun upperText(): String = nativeUpperText(handle)

    fun upperStyleTable(): IntArray = nativeUpperStyleTable(handle) ?: IntArray(0)

    fun takeLowerClear(): Boolean = nativeTakeLowerClear(handle)

    fun upperLines(): Int = nativeUpperLines(handle)

    fun storyVersion(): Int = nativeStoryVersion(handle)

    fun configureV4(lines: Int, cols: Int) = nativeConfigureV4(handle, lines, cols)

    fun statusLeft(): String = nativeStatusLeft(handle)

    fun statusRight(): String = nativeStatusRight(handle)

    fun takeDiagnostics(): String = nativeTakeDiagnostics(handle)

    fun lastError(): String = nativeLastError(handle)

    fun state(): Int = nativeState(handle)

    fun setDisplayCaps(statusLine: Boolean, screenSplit: Boolean, variablePitch: Boolean) {
        nativeSetDisplayCaps(handle, statusLine, screenSplit, variablePitch)
    }

    /** Flags 2 bit 1: the game wants a fixed-pitch font. */
    fun fixedPitch(): Boolean = nativeFixedPitch(handle)

    fun exportSession(): ByteArray? = nativeExportSession(handle)

    /** Null when the session loaded. */
    fun importSession(blob: ByteArray): String? = nativeImportSession(handle, blob)

    @Keep
    fun onSaveQuetzal(data: ByteArray): Boolean = host?.saveQuetzal(data) ?: false

    @Keep
    fun onRestoreQuetzal(): ByteArray? = host?.restoreQuetzal()

    @Keep
    fun onAwaitKey(timeoutTenths: Int): Int = host?.awaitKey(timeoutTenths) ?: 0

    @Keep
    fun onAwaitLine(timeoutTenths: Int): Int = host?.awaitLine(timeoutTenths) ?: 0

    @Keep
    fun onAwaitLineText(): String = host?.awaitedLine().orEmpty()

    @Keep
    fun onAwaitLineTerminator(): Int = host?.awaitedLineTerminator() ?: 13

    @Keep
    fun onSound(
        number: Int,
        effect: Int,
        volume: Int,
        repeats: Int,
        channel: Int,
        format: Int,
        data: ByteArray?,
    ) {
        host?.playSound(number, effect, volume, repeats, channel, format, data)
    }

    private external fun nativeCreate(): Long

    private external fun nativeDestroy(handle: Long)

    private external fun nativeLoad(handle: Long, story: ByteArray): String?

    private external fun nativeLoadWithBlorb(handle: Long, story: ByteArray, blorb: ByteArray): String?

    private external fun nativeSoundFinished(handle: Long, channel: Int)

    private external fun nativeRun(handle: Long): Int

    private external fun nativeProvideInput(handle: Long, line: String): Boolean

    private external fun nativeProvideInputTerminated(handle: Long, line: String, terminator: Int): Boolean

    private external fun nativeTakePrefill(handle: Long): String?

    private external fun nativeTerminators(handle: Long): IntArray?

    private external fun nativeTakeText(handle: Long): String

    private external fun nativeTakeStyleTable(handle: Long): IntArray?

    private external fun nativeUpperText(handle: Long): String

    private external fun nativeUpperStyleTable(handle: Long): IntArray?

    private external fun nativeTakeLowerClear(handle: Long): Boolean

    private external fun nativeUpperLines(handle: Long): Int

    private external fun nativeStoryVersion(handle: Long): Int

    private external fun nativeConfigureV4(handle: Long, lines: Int, cols: Int)

    private external fun nativeStatusLeft(handle: Long): String

    private external fun nativeStatusRight(handle: Long): String

    private external fun nativeTakeDiagnostics(handle: Long): String

    private external fun nativeLastError(handle: Long): String

    private external fun nativeState(handle: Long): Int

    private external fun nativeSetDisplayCaps(
        handle: Long,
        statusLine: Boolean,
        screenSplit: Boolean,
        variablePitch: Boolean,
    )

    private external fun nativeFixedPitch(handle: Long): Boolean

    private external fun nativeExportSession(handle: Long): ByteArray?

    private external fun nativeImportSession(handle: Long, blob: ByteArray): String?

    companion object {
        init {
            System.loadLibrary("quendor_jni")
        }

        @JvmStatic
        external fun nativeVersion(): String

        /** Versions 1–4. The core owns the check. */
        @JvmStatic
        fun storyVersionAccepted(version: Int): Boolean = nativeStoryVersionAccepted(version)

        @JvmStatic
        private external fun nativeStoryVersionAccepted(version: Int): Boolean

        @JvmStatic
        external fun nativeDecodeAiff(payload: ByteArray): ByteArray?
    }
}
