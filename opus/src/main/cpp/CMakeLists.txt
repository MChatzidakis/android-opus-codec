# Builds the JNI wrapper (libeasyopus.so) together with libopus, from pinned
# upstream source.
#
# Nothing here is prebuilt: `./gradlew :opus:assemble` produces both .so from
# source for every ABI. The first configure needs network access to clone the
# pinned libopus repository.
#
# libopusenc is deliberately NOT built -- this wrapper produces raw Opus packets
# and never used it. See "libopusenc" in the README for the consequences and for
# the recipe to add it back.
#
# All shared objects are linked 16 KB page-size aligned -- see the
# CMAKE_SHARED_LINKER_FLAGS block below, which must stay above the subprojects.

cmake_minimum_required(VERSION 3.16)   # required by opus 1.6.x

project(easyopus C CXX)

# ---------------------------------------------------------------------------
# Pinned dependency versions
# ---------------------------------------------------------------------------

set(OPUS_GIT_TAG "v1.6.1" CACHE STRING "libopus version to build")

# ---------------------------------------------------------------------------
# 16 KB page size support
# ---------------------------------------------------------------------------
# Google Play requires 16 KB page size support for apps targeting API 35+ on
# 64-bit devices. NDK r28+ links 16 KB-aligned by default; r27 and older need
# these flags explicitly. We set them unconditionally so the requirement is
# stated by this build rather than inherited from whichever NDK is installed.
#
# This MUST be set before the subprojects below are added: libopus comes from
# FetchContent and we cannot edit its CMakeLists.txt, so target_link_options()
# on easyopus alone would leave libopus.so unaligned. Mutating
# CMAKE_SHARED_LINKER_FLAGS here covers every shared object in one place.
#
# libopus makes no memory-page assumptions (no mmap, getpagesize,
# sysconf(_SC_PAGESIZE) or PAGE_SIZE), so alignment is the only thing needed --
# no source changes.
string(APPEND CMAKE_SHARED_LINKER_FLAGS
       " -Wl,-z,max-page-size=16384 -Wl,-z,common-page-size=16384")

# ---------------------------------------------------------------------------
# Dependency sources
# ---------------------------------------------------------------------------

include(FetchContent)

# Gradle configures each ABI in its own build directory. Point FetchContent at
# a shared location so the clone is done once for all four ABIs instead of once
# per ABI. Override OPUS_DEPS_DIR to relocate, or set
# FETCHCONTENT_SOURCE_DIR_OPUS to build against a local checkout with no network
# access at all.
get_filename_component(_default_deps_dir
                       "${CMAKE_CURRENT_SOURCE_DIR}/../../../.deps" ABSOLUTE)
set(OPUS_DEPS_DIR "${_default_deps_dir}"
    CACHE PATH "Shared download/build cache for fetched dependencies")
set(FETCHCONTENT_BASE_DIR "${OPUS_DEPS_DIR}")

# libopus build options. These must be set before FetchContent_MakeAvailable.
#
# OPUS_DRED and OPUS_OSCE (the 1.5/1.6 machine-learning features) are left OFF:
# they are opt-in upstream, and keeping them off means the build needs no
# downloaded DNN model blobs.
#
# OPUS_FIXED_POINT is left OFF, i.e. this is a float build. NOTE: this differs
# from the .so that used to be committed here, which was built with
# -DFIXED_POINT=1 and reported itself as "libopus unknown-fixed". Float is the
# upstream default and is fine on every device at minSdk 21.
set(OPUS_BUILD_SHARED_LIBRARY        ON  CACHE BOOL "" FORCE)
set(OPUS_BUILD_PROGRAMS              OFF CACHE BOOL "" FORCE)
set(OPUS_BUILD_TESTING               OFF CACHE BOOL "" FORCE)
set(OPUS_INSTALL_PKG_CONFIG_MODULE   OFF CACHE BOOL "" FORCE)
set(OPUS_INSTALL_CMAKE_CONFIG_MODULE OFF CACHE BOOL "" FORCE)
set(OPUS_FIXED_POINT                 OFF CACHE BOOL "" FORCE)
set(OPUS_ENABLE_FLOAT_API            ON  CACHE BOOL "" FORCE)
set(OPUS_DRED                        OFF CACHE BOOL "" FORCE)
set(OPUS_OSCE                        OFF CACHE BOOL "" FORCE)

# PATCH_COMMAND works around an upstream bug that breaks ARM builds when the DNN
# features are disabled -- see the patch script for the full explanation.
FetchContent_Declare(
        opus
        GIT_REPOSITORY https://github.com/xiph/opus.git
        GIT_TAG        ${OPUS_GIT_TAG}
        GIT_SHALLOW    TRUE
        PATCH_COMMAND  ${CMAKE_COMMAND}
                       -DOPUS_SRC=<SOURCE_DIR>
                       -P "${CMAKE_CURRENT_LIST_DIR}/third_party/patches/opus-arm-dnn-rtcd-guard.cmake")

FetchContent_MakeAvailable(opus)

# ---------------------------------------------------------------------------
# JNI wrapper
# ---------------------------------------------------------------------------

add_library(easyopus SHARED
            codec/CodecOpus.cpp
            utils/SamplesConverter.cpp
            easyopus.cpp)

find_library(log-lib log)

# opus.h comes from the opus target's interface include directories -- no headers
# are vendored here.
target_link_libraries(easyopus
                      opus
                      ${log-lib})
