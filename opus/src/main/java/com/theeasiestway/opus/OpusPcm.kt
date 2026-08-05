package com.theeasiestway.opus

/**
 * Stateless conversion of 16-bit PCM between samples and their little-endian byte layout.
 *
 * Useful when a source and a sink disagree — `AudioRecord.read` fills a `ByteArray` while
 * `AudioTrack.write` also accepts a `ShortArray`. [OpusEncoder] and [OpusDecoder] accept
 * and return both layouts directly, so this is not needed on the codec path.
 *
 * These must never be applied to an encoded Opus packet: a packet is a byte string of
 * arbitrary length with no representation as 16-bit samples, and an odd-length packet
 * cannot survive the round trip.
 */
object OpusPcm {

    /** @return the samples, or null if [bytes] is empty. A trailing odd byte is dropped. */
    external fun toShorts(bytes: ByteArray): ShortArray?

    /** @return little-endian bytes, or null if [shorts] is empty. */
    external fun toBytes(shorts: ShortArray): ByteArray?

    init { OpusNative.ensureLoaded() }
}
