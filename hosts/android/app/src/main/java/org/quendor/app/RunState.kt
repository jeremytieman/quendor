package org.quendor.app

/**
 * Mirrors quendor::RunState. nativeRun and nativeState return these values.
 */
object RunState {
    const val RUNNING = 0
    const val QUIT = 1
    const val ERROR = 2
    const val NEED_INPUT = 3
}
