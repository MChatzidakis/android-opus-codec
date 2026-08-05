# android-opus-codec

Android wrapper around [libopus 1.6.1](https://opus-codec.org/release/stable/2025/12/15/libopus-1_6.html), written in C++ and Kotlin.

libopus is **built from pinned upstream source** as part of the Gradle build — no binaries are checked into this repository. The shipped `.so` files are **16 KB page-size aligned**, as Google Play requires for apps targeting Android 15 (API 35) and above on 64-bit devices.

This library produces **raw Opus packets**; it does not write `.opus`/`.ogg` files. See [libopusenc](#libopusenc) if you need container output.

## Supported features

1. Encoding PCM audio into Opus, and decoding Opus back into PCM
2. Sample rates of 8000, 12000, 16000, 24000 and 48000 Hz
3. Mono or stereo
4. All Opus frame sizes, plus `FrameSize._custom(n)`
5. Input and output as either bytes or shorts, with helpers to convert between them
6. Bitrate and complexity settings
7. In-band FEC / packet-loss concealment on decode
8. Independent per-instance encoders and decoders — see [Instances and thread safety](#instances-and-thread-safety)

## Requirements

| | |
|---|---|
| minSdk | 21 |
| ABIs | armeabi-v7a, arm64-v8a, x86, x86_64 |
| NDK | r27.1 (`27.1.12297006`) |
| CMake | 3.22.1 (libopus 1.6.x needs ≥ 3.16) |
| AGP / Gradle | 4.2.2 / 6.7.1 |
| JDK | **11** — Gradle 6.7.1 does not run on Java 17 |

Building also needs network access on the first configure, to clone libopus.

## Instances and thread safety

Each `Opus` object owns its **own** native encoder and decoder, so instances are fully independent — one stream's state never leaks into another. The encoder and decoder are independent of each other as well, so initialise only the one you need.

An Opus encoder/decoder carries per-stream state (prediction, PLC, resampler), which means:

- **one instance per audio stream** — never share one instance between concurrent streams, or their audio will interleave into each other
- **do not call the same operation concurrently on one instance** — two threads calling `encode` on the same instance (or two calling `decode`) will corrupt that codec's state. Confine each stream to one thread, or serialise access yourself.
- **decode packets in arrival order** — a lock gives mutual exclusion, not ordering

Encoding and decoding on the *same* instance from two different threads **is** safe: they use separate native codecs and share no state. Only same-operation concurrency is a problem.

> Versions before this one kept a single process-wide codec in the native layer, so every `Opus` object shared one encoder and one decoder no matter how many you created. If you worked around that with a pool or a lock, you no longer need to.

## How to use

#### Init

`encoderInit` / `decoderInit` return `0` on success and `-1` on failure; the specific opus error is written to logcat under the `CodecOpus` tag. Initialise only the half you need.

```kotlin
val SAMPLE_RATE = Constants.SampleRate._48000()       // sample rate of the input audio
val CHANNELS    = Constants.Channels.stereo()          // mono() or stereo()
val APPLICATION = Constants.Application.audio()        // audio(), voip() or lowdelay()
val FRAME_SIZE  = Constants.FrameSize._960()           // 20 ms at 48000 Hz

val codec = Opus()
codec.encoderInit(SAMPLE_RATE, CHANNELS, APPLICATION)
codec.decoderInit(SAMPLE_RATE, CHANNELS)
```

Frame size must be a real Opus frame duration (2.5–60 ms) for the sample rate. At 48000 Hz that means 120, 240, 480, 960, 1920 or 2880 samples per channel; at 8000 Hz, 20 through 480.

#### Configure the encoder (optional)

```kotlin
codec.encoderSetComplexity(Constants.Complexity.instance(10))
codec.encoderSetBitrate(Constants.Bitrate.max())       // or .auto() / .instance(bps)
```

`Bitrate.max()` tells the encoder to use as much rate as the output buffer allows.

#### Encode

```kotlin
val frame = ...                                        // one frame of PCM, ByteArray or ShortArray
val encoded = codec.encode(frame, FRAME_SIZE)          // null if encoding failed
```

#### Decode

```kotlin
val decoded = codec.decode(encoded, FRAME_SIZE)        // null if decoding failed
```

`FRAME_SIZE` here is the **capacity** of the output — it must be at least as large as any packet you might receive, so use the largest frame duration your stream can carry (at most 120 ms: 5760 samples at 48000 Hz, 960 at 8000 Hz).

The third parameter enables FEC reconstruction and defaults to `0`:

```kotlin
codec.decode(nextPacket, FRAME_SIZE, fec = 1)
```

Pass `1` **only** when you have detected a lost packet and are feeding the *following* packet to reconstruct it — it does not mean "enable error correction". For normal sequential decoding leave it at `0`.

#### Convert between bytes and shorts

```kotlin
val shorts: ShortArray? = codec.convert(bytes)
val bytes:  ByteArray?  = codec.convert(shorts)
```

#### Release

```kotlin
codec.encoderRelease()
codec.decoderRelease()
```

Release when the **stream** ends, not just at app shutdown — each instance holds native memory until then. Releasing one half does not affect the other, and never affects any other instance. Calling `encode`/`decode` after release returns `null` and logs that the codec was not initialised.

## Consuming the AAR

`opus.aar` in the repository root is a compiled build of the `opus` module. Drop it into your project's `libs` folder and declare it:

```groovy
dependencies {
    implementation files('libs/opus.aar')
}
```

The AAR contains `libopus.so` and `libeasyopus.so` for all four ABIs — eight `.so` in total.

If your app targets API 35+ and is on **AGP 8.5.1+**, keep native libraries **uncompressed** so they get correct 16 KB zipalign. On older AGP, package them compressed instead:

```groovy
android { packagingOptions { jniLibs { useLegacyPackaging true } } }
```

The sample `app` module in this repo is on AGP 4.2 and does exactly that.

## Project structure

- **app** — a sample app demonstrating encoding, decoding and converting by capturing audio from the mic and playing it back through the speaker. Use headphones; otherwise there may be echo at high volume.
- **opus** — the C++ codec wrapper (`CodecOpusEncoder` / `CodecOpusDecoder`), the JNI layer, and the Kotlin API.

## Building the native libraries

```
./gradlew :opus:assembleRelease
```

This compiles libopus from source and produces `libopus.so` and `libeasyopus.so` for all four ABIs. The **first** configure clones libopus, so it needs network access; later builds reuse the cache in `opus/.deps/` (git-ignored).

#### Version

Pinned in `opus/src/main/cpp/CMakeLists.txt` — change `OPUS_GIT_TAG` to move it.

| Library | Version | Build |
|---|---|---|
| libopus | `v1.6.1` | upstream CMake, via `FetchContent` |

libopus is built **float** (not fixed-point), with the DNN features (DRED/OSCE) disabled so no model data is needed. A patch in `opus/src/main/cpp/third_party/patches/` works around an upstream bug that breaks ARM builds when those features are off — see the script for details.

To build against a local checkout instead of cloning, set `FETCHCONTENT_SOURCE_DIR_OPUS`.

## 16 KB page size

All shipped `.so` are linked 16 KB page-size aligned, as Google Play requires for apps targeting Android 15 (API 35)+ on 64-bit devices. The flags are applied in `opus/src/main/cpp/CMakeLists.txt` via `CMAKE_SHARED_LINKER_FLAGS`, **before** any subproject is added, so they cover libopus as well as the JNI wrapper.

To verify — check every `.so`, not just `libeasyopus.so`:

```
llvm-objdump -p libopus.so | grep -A1 LOAD    # every LOAD must show align 2**14
```

## libopusenc

**This project does not build or ship libopusenc.** Older revisions linked it, but the `libopusenc.so` they shipped was an empty stub (5.5 KB, exporting zero `ope_*` symbols — the vendored `Android.mk` never compiled a single source file due to a bad `find` invocation, and it also omitted the mandatory `RANDOM_PREFIX`/`OUTSIDE_SPEEX` defines). No code ever called it, so nothing broke; it was only a `DT_NEEDED` entry that had to be present for `System.loadLibrary("easyopus")` to succeed.

#### Consequences

libopusenc writes **Ogg-encapsulated `.opus` files and live streams**. Without it:

- The codec emits **raw Opus packets** only. `encode()` gives you the compressed payload for one frame — nothing more.
- You cannot produce a playable `.opus`/`.ogg` file from this library. Writing one requires Ogg page framing plus `OpusHead`/`OpusTags` headers.
- If you need a file or a stream, either add libopusenc back (below) or mux the packets yourself — e.g. with `MediaMuxer`, or into WebM/Matroska/CAF, or over RTP.

Decoding, encoding, FEC and all the sample-rate/channel/bitrate/complexity settings documented above are unaffected — they are pure libopus.

#### Adding it back

libopusenc depends only on libopus (it does its own Ogg muxing, so libogg is *not* needed) and ships **autotools only — no CMake build**, so you must supply one. In `opus/src/main/cpp/CMakeLists.txt`, re-add the pin and the fetch:

```cmake
set(LIBOPUSENC_GIT_TAG "v0.2.1" CACHE STRING "libopusenc version to build")

# No top-level CMakeLists.txt upstream, so MakeAvailable only downloads it.
FetchContent_Declare(
        libopusenc
        GIT_REPOSITORY https://github.com/xiph/libopusenc.git
        GIT_TAG        ${LIBOPUSENC_GIT_TAG}
        GIT_SHALLOW    TRUE)

FetchContent_MakeAvailable(opus libopusenc)
add_subdirectory(third_party/libopusenc)
```

then add `opusenc` to `target_link_libraries(easyopus ...)`, and create `opus/src/main/cpp/third_party/libopusenc/CMakeLists.txt`:

```cmake
set(OPUSENC_DIR "${libopusenc_SOURCE_DIR}")

# Exactly the libopusenc_la_SOURCES list from upstream Makefile.am.
add_library(opusenc SHARED
            "${OPUSENC_DIR}/src/ogg_packer.c"
            "${OPUSENC_DIR}/src/opus_header.c"
            "${OPUSENC_DIR}/src/opusenc.c"
            "${OPUSENC_DIR}/src/picture.c"
            "${OPUSENC_DIR}/src/resample.c"
            "${OPUSENC_DIR}/src/unicode_support.c")

target_include_directories(opusenc
                           PUBLIC  "${OPUSENC_DIR}/include"
                           PRIVATE "${OPUSENC_DIR}/src")

target_compile_definitions(opusenc PRIVATE
                           OUTSIDE_SPEEX               # Makefile.am:3 -- mandatory
                           RANDOM_PREFIX=libopusenc    # Makefile.am:3 -- mandatory
                           OPE_BUILD                   # configure.ac:31
                           RESAMPLE_FULL_SINC_TABLE=1  # configure.ac:90
                           OP_HAVE_LRINTF=1            # configure.ac:103
                           PACKAGE_NAME=\"libopusenc\"
                           PACKAGE_VERSION=\"0.2.1\")

# Safe because OPE_BUILD makes OPE_EXPORT expand to visibility("default");
# this keeps the bundled speex resampler internal.
target_compile_options(opusenc PRIVATE -fvisibility=hidden)

target_link_libraries(opusenc PRIVATE Opus::opus m)
```

Two defines are easy to miss and both are hard failures: `src/speex_resampler.h` has an `#error` if `RANDOM_PREFIX` is unset, and `OUTSIDE_SPEEX` is what makes `resample.c` use the bundled headers. Do **not** define `HAVE_CONFIG_H` (there is no generated `config.h`), and leave `OP_FIXED_POINT` undefined to match the float libopus build.

Building it is only half the job: nothing in the JNI layer calls libopusenc, so you must also add bindings for the `ope_*` API before it does anything useful.
