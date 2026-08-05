package com.theeasiestway.opus

import android.util.Log

/**
 * Loads libeasyopus once, on first touch of any Opus type.
 *
 * A load failure is logged rather than thrown, so that merely referencing these classes
 * cannot crash the process. The first native call then fails with UnsatisfiedLinkError,
 * which is what a caller sees and can handle.
 */
internal object OpusNative {

    init {
        try {
            System.loadLibrary("easyopus")
        } catch (e: Throwable) {
            Log.e("OpusCodec", "Couldn't load opus library: $e")
        }
    }

    /** Referencing this from a companion `init` is what forces the load above to run. */
    fun ensureLoaded() = Unit
}
