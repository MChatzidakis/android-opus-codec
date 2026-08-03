# android-opus-codec
Android wrapper around [libopus 1.6.1](https://opus-codec.org/release/stable/2025/12/15/libopus-1_6.html) written on C++ and Kotlin.

libopus is **built from pinned upstream source** as part of the Gradle build — no binaries are checked into this repository. The shipped `.so` files are **16 KB page-size aligned**, as required by Google Play for apps targeting Android 15 (API 35) and above on 64-bit devices.

This library produces **raw Opus packets**; it does not write `.opus`/`.ogg` files. See [libopusenc](#libopusenc) if you need container output.

## Supported features:
1. Encoding PCM audio into Opus.
2. Decoding Opus audio into PCM.
3. Sample rate of input audio from 8000Hz to 48000Hz.
4. Different frame sizes.
5. Mono or stereo input audio.
6. Input in bytes or shorts.
7. Output in bytes or shorts.
8. Convert from bytes to shorts and vice versa.
9. Bitrate setting.
10. Complexity setting.

## Supported ABIs:
armeabi-v7a, arm64-v8a, x86, x86_64

## How to use

#### Init encoder and decoder:
```kotlin
val SAMPLE_RATE = Constants.SampleRate._48000()       // samlpe rate of the input audio
val CHANNELS = Constants.Channels.stereo()            // type of the input audio mono or stereo 
val APPLICATION = Constants.Application.audio()       // coding mode of the encoder
var FRAME_SIZE = Constants.FrameSize._120()           // default frame size for 48000Hz

val codec = Opus()                                    // getting Codec instance
codec.encoderInit(SAMPLE_RATE, CHANNELS, APPLICATION) // init encoder
codec.decoderInit(SAMPLE_RATE, CHANNELS)              // init decoder
```

#### Setup the encoder:
```kotlin
/* this step is optional because the encoder can use default values */
val COMPLEXITY = Constants.Complexity.instance(10)    // encoder's algorithmic complexity 
val BITRATE = Constants.Bitrate.max()                 // encoder's bitrate
codec.encoderSetComplexity(COMPLEXITY)                // complexity setup
codec.encoderSetBitrate(BITRATE)                      // bitrate setup
```

#### Encoding:
```kotlin
val frame = ...                                       // get a chunk of audio from some source as an array of bytes or shorts
val encoded = codec.encode(frame, FRAME_SIZE)         // encode the audio chunk into Opus
if (encoded != null) Log.d("Opus", "encoded chunk size: ${encoded.size}")
```

#### Decoding:
```kotlin
val decoded = codec.decode(encoded, FRAME_SIZE)       // decode a chunk of audio into PCM
if (decoded != null) Log.d("Opus", "decoded chunk size: ${decoded.size}")
```

#### Releasing resources when the app closes:
```kotlin
codec.encoderRelease()
codec.decoderRelease()
```

## Project structure
#### Project consists of two modules:
- **app** - here you can find a sample app that demonsrates ecoding, decoding and converting procedures by capturing an audio from device's mic and play it from a loud speaker. I recommend to check this app using a headphones, otherwise there may be echo in a hight levels of volume.
- **opus** - here you can find a C++ class that interacts with [libopus 1.6.1](https://opus-codec.org/release/stable/2025/12/15/libopus-1_6.html) and JNI wrapper for interacting with it from Java/Kotlin layer.

## Building the native libraries

`libopus` is compiled from upstream source by the normal Gradle build — there are no checked-in binaries:

```
./gradlew :opus:assembleRelease
```

This produces `libopus.so` and `libeasyopus.so` for all four ABIs. The **first** configure clones libopus, so it needs network access; later builds reuse the cache in `opus/.deps/` (git-ignored).

#### Versions

The version is pinned in `opus/src/main/cpp/CMakeLists.txt` — change `OPUS_GIT_TAG` to move it.

| Library | Version | Build |
|---|---|---|
| libopus | `v1.6.1` | upstream CMake, via `FetchContent` |

libopus is built **float** (not fixed-point), with the DNN features (DRED/OSCE) disabled so no model data is needed. A patch in `third_party/patches/` works around an upstream bug that breaks ARM builds when those features are off — see the script for details.

To build against a local checkout instead of cloning, set `FETCHCONTENT_SOURCE_DIR_OPUS`.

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

#### 16 KB page size

All shipped `.so` are linked 16 KB page-size aligned, as Google Play requires for apps targeting Android 15 (API 35)+ on 64-bit devices. To verify:

```
llvm-objdump -p libopus.so | grep -A1 LOAD    # every LOAD must show align 2**14
```

Consumers on AGP 8.5.1+ should package the libraries **uncompressed** to get correct 16 KB zipalign. The sample `app` module in this repo is on AGP 4.2 and therefore sets `packagingOptions.jniLibs.useLegacyPackaging true` instead.

#### Compiled library:
- **opus.aar** - it's a compiled library of **opus** module that mentioned above, it placed in a root directory of the project, you can easily add it to your project using gradle dependencies. First you have to place **opus.aar** in the libs folder of your project and then add to your build.gradle the following:
````groovy
dependencies {
    api fileTree(dir: 'libs', include: '*.jar')       // this line is necessary in order to allow gradle to take opus.aar from "libs" dir
    api files('libs/opus.aar')                        // dependency for opus.aar library
    ...                                               // other dependencies
}
````
