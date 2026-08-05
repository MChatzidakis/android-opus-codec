package com.theeasiestway.opus

import android.util.Log


//
// Created by Loboda Alexey on 21.05.2020.
//

class Opus {

    companion object {

        val TAG = "CodecOpus"

        init {
            try { System.loadLibrary("easyopus") }
            catch (e: Throwable) { Log.e(TAG, "Couldn't load opus library: $e") }
        }
    }

    // Native CodecOpusEncoder / CodecOpusDecoder pointers owned by this instance.
    // 0 means "not initialised". Volatile so that initialising on one thread and using
    // on another is safe; concurrent use of the same instance still is not.
    @Volatile
    private var encoderHandle: Long = 0L

    @Volatile
    private var decoderHandle: Long = 0L

    //
    // Encoder
    //

    fun encoderInit(sampleRate: Constants.SampleRate, channels: Constants.Channels, application: Constants.Application): Int {
        encoderRelease()
        // Test against 0, never by sign: on arm64 a valid tagged heap pointer is negative
        // when read as a signed Long. The native layer logs the opus error on failure.
        val handle = nativeEncoderCreate(sampleRate.v, channels.v, application.v)
        if (handle == 0L) return -1
        encoderHandle = handle
        return 0
    }
    private external fun nativeEncoderCreate(sampleRate: Int, numChannels: Int, application: Int): Long

    fun encoderSetBitrate(bitrate: Constants.Bitrate): Int {
        return nativeEncoderSetBitrate(encoderHandle, bitrate.v)
    }
    private external fun nativeEncoderSetBitrate(handle: Long, bitrate: Int): Int

    fun encoderSetComplexity(complexity: Constants.Complexity): Int {
        return nativeEncoderSetComplexity(encoderHandle, complexity.v)
    }
    private external fun nativeEncoderSetComplexity(handle: Long, complexity: Int): Int

    fun encode(bytes: ByteArray, frameSize: Constants.FrameSize): ByteArray? {
        return nativeEncodeBytes(encoderHandle, bytes, frameSize.v)
    }
    private external fun nativeEncodeBytes(handle: Long, bytes: ByteArray, frameSize: Int): ByteArray?

    fun encode(shorts: ShortArray, frameSize: Constants.FrameSize): ShortArray? {
        return nativeEncodeShorts(encoderHandle, shorts, frameSize.v)
    }
    private external fun nativeEncodeShorts(handle: Long, shorts: ShortArray, frameSize: Int): ShortArray?

    fun encoderRelease() {
        val handle = encoderHandle
        encoderHandle = 0L
        if (handle != 0L) nativeEncoderDestroy(handle)
    }
    private external fun nativeEncoderDestroy(handle: Long)

    //
    // Decoder
    //

    fun decoderInit(sampleRate: Constants.SampleRate, channels: Constants.Channels): Int {
        decoderRelease()
        // Test against 0, never by sign: on arm64 a valid tagged heap pointer is negative
        // when read as a signed Long. The native layer logs the opus error on failure.
        val handle = nativeDecoderCreate(sampleRate.v, channels.v)
        if (handle == 0L) return -1
        decoderHandle = handle
        return 0
    }
    private external fun nativeDecoderCreate(sampleRate: Int, numChannels: Int): Long

    fun decode(bytes: ByteArray, frameSize: Constants.FrameSize, fec: Int = 0): ByteArray? {
        return nativeDecodeBytes(decoderHandle, bytes, frameSize.v, fec)
    }
    private external fun nativeDecodeBytes(handle: Long, bytes: ByteArray, frameSize: Int, fec: Int): ByteArray?

    fun decode(shorts: ShortArray, frameSize: Constants.FrameSize, fec: Int = 0): ShortArray? {
        return nativeDecodeShorts(decoderHandle, shorts, frameSize.v, fec)
    }
    private external fun nativeDecodeShorts(handle: Long, shorts: ShortArray, frameSize: Int, fec: Int): ShortArray?

    fun decoderRelease() {
        val handle = decoderHandle
        decoderHandle = 0L
        if (handle != 0L) nativeDecoderDestroy(handle)
    }
    private external fun nativeDecoderDestroy(handle: Long)

    //
    // Utils
    //

    external fun convert(bytes: ByteArray): ShortArray?
    external fun convert(shorts: ShortArray): ByteArray?
}
