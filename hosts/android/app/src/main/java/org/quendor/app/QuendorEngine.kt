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

    fun run(): Int = nativeRun(handle)

    fun provideInput(line: String): Boolean = nativeProvideInput(handle, line)

    fun takeText(): String = nativeTakeText(handle)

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

    private external fun nativeCreate(): Long

    private external fun nativeDestroy(handle: Long)

    private external fun nativeLoad(handle: Long, story: ByteArray): String?

    private external fun nativeRun(handle: Long): Int

    private external fun nativeProvideInput(handle: Long, line: String): Boolean

    private external fun nativeTakeText(handle: Long): String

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

        /** V3 pause: versions 1–3. The core owns the check. */
        @JvmStatic
        fun storyVersionAccepted(version: Int): Boolean = nativeStoryVersionAccepted(version)

        @JvmStatic
        private external fun nativeStoryVersionAccepted(version: Int): Boolean
    }
}
