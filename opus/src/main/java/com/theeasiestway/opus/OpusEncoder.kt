package com.theeasiestway.opus

import android.util.Log
import java.io.Closeable
import java.util.concurrent.atomic.AtomicLong

/**
 * An Opus encoder: **one instance is one stream.**
 *
 * An Opus encoder carries per-stream state, so create one instance per recording session,
 * feed it that session's audio in order, and [close] it when the session ends.
 *
 * ### Threading
 *
 * Confine an instance to one thread: the thread that encodes must also be the one that
 * calls [close]. This class is deliberately **not** thread-safe, and no lock could make it
 * so — sharing an instance between concurrent streams interleaves their state and garbles
 * both, which is a correctness problem no mutual exclusion can fix.
 *
 * Handing an instance off between threads sequentially is fine (create on one, encode on
 * another) as long as the handoff itself establishes a happens-before edge, which
 * `Thread.start`, an executor submit and a coroutine dispatch all do.
 *
 * What is guaranteed regardless:
 *
 *  - [close] is idempotent — calling it twice, or from two threads, destroys the encoder
 *    at most once
 *  - calls after [close] are logged and return null rather than dereferencing a dead
 *    pointer
 *
 * What is **not** guaranteed: calling [close] on one thread while another is inside
 * [encode] is a use-after-free. That is what confining an instance to one thread avoids.
 *
 * The instance holds native memory that the garbage collector cannot see or reclaim, so
 * [close] is required — prefer `use { }`.
 *
 * @throws IllegalStateException if libopus rejects the parameters; the opus error is
 *         logged under the `OpusEncoder` tag.
 */
class OpusEncoder(
    sampleRate: Constants.SampleRate,
    channels: Constants.Channels,
    application: Constants.Application
) : Closeable {

    // The native CodecOpusEncoder pointer; 0 once closed.
    //
    // AtomicLong rather than a plain Long for two reasons. First, close() needs to read
    // the pointer and clear it as one step, so a second close cannot see the same live
    // pointer and destroy it again. Second, the JMM permits a non-volatile 64-bit field to
    // be observed half-written, and a torn pointer is a wild pointer -- safe publication
    // already rules that out in practice, this rules it out by construction. Reads on the
    // encode path are plain volatile loads with no atomic read-modify-write.
    private val handle = AtomicLong(nativeCreate(sampleRate.v, channels.v, application.v))

    init {
        // Test against 0, never by sign: on arm64 a valid tagged heap pointer reads as a
        // negative signed Long, so a sign check would reject working encoders.
        if (handle.get() == 0L) {
            throw IllegalStateException(
                "Couldn't create an Opus encoder (sampleRate=${sampleRate.v}, " +
                        "channels=${channels.v}, application=${application.v}) -- " +
                        "the opus error is logged under the $TAG tag"
            )
        }
    }

    fun setBitrate(bitrate: Constants.Bitrate): Int {
        val h = handle.get()
        if (h == 0L) return useAfterClose("setBitrate")
        return nativeSetBitrate(h, bitrate.v)
    }

    fun setComplexity(complexity: Constants.Complexity): Int {
        val h = handle.get()
        if (h == 0L) return useAfterClose("setComplexity")
        return nativeSetComplexity(h, complexity.v)
    }

    /**
     * @param pcm 16-bit little-endian PCM, channels interleaved. Must hold
     *            `frameSize * channels` samples, i.e. `frameSize * channels * 2` bytes.
     * @return the encoded Opus packet, or null if encoding failed.
     */
    fun encode(pcm: ByteArray, frameSize: Constants.FrameSize): ByteArray? {
        val h = handle.get()
        if (h == 0L) {
            useAfterClose("encode")
            return null
        }
        return nativeEncodeBytes(h, pcm, frameSize.v)
    }

    /**
     * @param pcm 16-bit PCM samples, channels interleaved. Must hold
     *            `frameSize * channels` samples.
     * @return the encoded Opus packet, or null if encoding failed.
     */
    fun encode(pcm: ShortArray, frameSize: Constants.FrameSize): ByteArray? {
        val h = handle.get()
        if (h == 0L) {
            useAfterClose("encode")
            return null
        }
        return nativeEncodeShorts(h, pcm, frameSize.v)
    }

    /** Releases the native encoder. Idempotent; further calls on this instance fail softly. */
    override fun close() {
        val h = handle.getAndSet(0L)
        if (h != 0L) nativeDestroy(h)
    }

    private fun useAfterClose(method: String): Int {
        Log.e(TAG, "$method() called after close()")
        return -1
    }

    private external fun nativeCreate(sampleRate: Int, numChannels: Int, application: Int): Long
    private external fun nativeDestroy(handle: Long)
    private external fun nativeSetBitrate(handle: Long, bitrate: Int): Int
    private external fun nativeSetComplexity(handle: Long, complexity: Int): Int
    private external fun nativeEncodeBytes(handle: Long, pcm: ByteArray, frameSize: Int): ByteArray?
    private external fun nativeEncodeShorts(handle: Long, pcm: ShortArray, frameSize: Int): ByteArray?

    companion object {
        private const val TAG = "OpusEncoder"

        init { OpusNative.ensureLoaded() }
    }
}
