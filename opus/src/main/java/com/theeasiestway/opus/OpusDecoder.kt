package com.theeasiestway.opus

import android.util.Log
import java.io.Closeable
import java.util.concurrent.atomic.AtomicLong

/**
 * An Opus decoder: **one instance is one stream.**
 *
 * An Opus decoder carries per-stream state (prediction, packet-loss concealment), so create
 * one instance per stream, feed it that stream's packets in arrival order, and [close] it
 * when the stream ends.
 *
 * ### Threading
 *
 * Confine an instance to one thread: the thread that decodes must also be the one that
 * calls [close]. This class is deliberately **not** thread-safe, and no lock could make it
 * so — sharing an instance between concurrent streams interleaves their state and garbles
 * all of them, and mutual exclusion is not ordering.
 *
 * Handing an instance off between threads sequentially is fine (create on one, decode on
 * another) as long as the handoff itself establishes a happens-before edge, which
 * `Thread.start`, an executor submit and a coroutine dispatch all do.
 *
 * What is guaranteed regardless:
 *
 *  - [close] is idempotent — calling it twice, or from two threads, destroys the decoder
 *    at most once
 *  - calls after [close] are logged and return null rather than dereferencing a dead
 *    pointer
 *
 * What is **not** guaranteed: calling [close] on one thread while another is inside
 * [decode] is a use-after-free. That is what confining an instance to one thread avoids.
 *
 * The instance holds native memory that the garbage collector cannot see or reclaim, so
 * [close] is required — prefer `use { }`.
 *
 * @throws IllegalStateException if libopus rejects the parameters; the opus error is
 *         logged under the `OpusDecoder` tag.
 */
class OpusDecoder(
    sampleRate: Constants.SampleRate,
    channels: Constants.Channels
) : Closeable {

    // See OpusEncoder for why this is an AtomicLong rather than a plain Long.
    private val handle = AtomicLong(nativeCreate(sampleRate.v, channels.v))

    init {
        // Test against 0, never by sign: on arm64 a valid tagged heap pointer reads as a
        // negative signed Long, so a sign check would reject working decoders.
        if (handle.get() == 0L) {
            throw IllegalStateException(
                "Couldn't create an Opus decoder (sampleRate=${sampleRate.v}, " +
                        "channels=${channels.v}) -- the opus error is logged under the $TAG tag"
            )
        }
    }

    /**
     * Decodes one packet to PCM samples.
     *
     * @param packet    a single Opus packet.
     * @param frameSize output capacity in samples per channel. Must be at least as large
     *                  as the packet's frame; it is also the amount of audio generated
     *                  when [fec] asks for concealment, so sizing it far above the real
     *                  frame adds latency on packet loss.
     * @param fec       1 to reconstruct a lost packet from the next one's in-band FEC.
     * @return 16-bit PCM samples, channels interleaved, or null if the packet could not
     *         be decoded.
     */
    fun decode(packet: ByteArray, frameSize: Constants.FrameSize, fec: Int = 0): ShortArray? {
        val h = handle.get()
        if (h == 0L) {
            useAfterClose("decode")
            return null
        }
        return nativeDecodeToShorts(h, packet, frameSize.v, fec)
    }

    /**
     * As [decode], but returns the PCM as 16-bit little-endian bytes — the layout
     * `AudioTrack` and WAV files expect.
     */
    fun decodeToBytes(packet: ByteArray, frameSize: Constants.FrameSize, fec: Int = 0): ByteArray? {
        val h = handle.get()
        if (h == 0L) {
            useAfterClose("decodeToBytes")
            return null
        }
        return nativeDecodeToBytes(h, packet, frameSize.v, fec)
    }

    /** Releases the native decoder. Idempotent; further calls on this instance fail softly. */
    override fun close() {
        val h = handle.getAndSet(0L)
        if (h != 0L) nativeDestroy(h)
    }

    private fun useAfterClose(method: String) {
        Log.e(TAG, "$method() called after close()")
    }

    private external fun nativeCreate(sampleRate: Int, numChannels: Int): Long
    private external fun nativeDestroy(handle: Long)
    private external fun nativeDecodeToShorts(handle: Long, packet: ByteArray, frameSize: Int, fec: Int): ShortArray?
    private external fun nativeDecodeToBytes(handle: Long, packet: ByteArray, frameSize: Int, fec: Int): ByteArray?

    companion object {
        private const val TAG = "OpusDecoder"

        init { OpusNative.ensureLoaded() }
    }
}
