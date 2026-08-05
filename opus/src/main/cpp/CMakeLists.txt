# Builds the JNI wrapper (libeasyopus.so) together with libopus, from pinned
# upstream source.
#
# Nothing here is prebuilt: `./gradlew :opus:assemble` compiles libopus from
# source for every ABI and links it statically into libeasyopus.so, so one shared
# object ships per ABI. The first configure needs network access to clone the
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
# libeasyopus.so is currently the only shared object here, since libopus is linked
# statically -- but these stay on CMAKE_SHARED_LINKER_FLAGS, set before the
# subprojects are added, rather than on target_link_options(easyopus). libopus comes
# from FetchContent and its CMakeLists.txt is not ours to edit, so if it is ever
# switched back to a shared library, target-scoped flags would silently ship an
# unaligned libopus.so. This way alignment covers every shared object by default.
#
# libopus makes no memory-page assumptions (no mmap, getpagesize,
# sysconf(_SC_PAGESIZE) or PAGE_SIZE), so alignment is the only thing needed --
# no source changes.
string(APPEND CMAKE_SHARED_LINKER_FLAGS
       " -Wl,-z,max-page-size=16384 -Wl,-z,common-page-size=16384")

# ---------------------------------------------------------------------------
# Static libopus
# ---------------------------------------------------------------------------
# libopus is built as a static library and linked into libeasyopus.so (see
# OPUS_BUILD_SHARED_LIBRARY below), which needs two things from every subproject
# and so must also be set before they are added.

# Objects that end up inside a shared library must be position independent. The
# NDK compiles -fPIC by default; state it rather than depend on that default.
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# Per-function and per-data sections, so --gc-sections can drop the parts of
# libopus this wrapper never calls (multistream, repacketizer, projection).
string(APPEND CMAKE_C_FLAGS   " -ffunction-sections -fdata-sections")
string(APPEND CMAKE_CXX_FLAGS " -ffunction-sections -fdata-sections")
string(APPEND CMAKE_SHARED_LINKER_FLAGS " -Wl,--gc-sections")

# ---------------------------------------------------------------------------
# Dependency sources
# ---------------------------------------------------------------------------

include(FetchContent)

# FetchContent is deliberately left on its default, per-ABI base directory
# (${CMAKE_BINARY_DIR}/_deps), so each ABI clones and builds libopus in isolation.
#
# Do NOT point FETCHCONTENT_BASE_DIR at a shared path to save the repeated clone:
# FetchContent derives opus_BINARY_DIR from it too, so every ABI and build variant
# would compile libopus into the same object directory and overwrite each other's
# output. Ninja only checks that an object is newer than its sources, not which
# architecture wrote it, so an incremental build then links whatever was compiled
# last -- a link failure at best, and a release .so built from debug objects at
# worst. The clone is cached in the ABI's build directory across incremental
# builds; only `clean` pays for it again.
#
# Set FETCHCONTENT_SOURCE_DIR_OPUS to build against a local checkout with no
# network access at all.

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
#
# OPUS_BUILD_SHARED_LIBRARY is OFF so that libopus is linked *into*
# libeasyopus.so instead of shipping alongside it. Two reasons, both about the
# app's single flat namespace for native libraries:
#
#  1. An APK holds one lib/<abi>/libopus.so. Any other dependency that ships its
#     own (an ExoPlayer opus extension, a differently built WebRTC) collides at
#     merge time, and the usual `pickFirst` escape silently binds one consumer to
#     the other's libopus -- which may be a fixed-point build where this is float.
#  2. A shared libopus.so exports ~87 opus_* symbols into the global namespace,
#     so any library with undefined opus_* references binds to ours regardless of
#     which build it expected. --exclude-libs below removes them entirely.
set(OPUS_BUILD_SHARED_LIBRARY        OFF CACHE BOOL "" FORCE)
set(OPUS_BUILD_PROGRAMS              OFF CACHE BOOL "" FORCE)
set(OPUS_BUILD_TESTING               OFF CACHE BOOL "" FORCE)
set(OPUS_INSTALL_PKG_CONFIG_MODULE   OFF CACHE BOOL "" FORCE)
set(OPUS_INSTALL_CMAKE_CONFIG_MODULE OFF CACHE BOOL "" FORCE)
set(OPUS_FIXED_POINT                 OFF CACHE BOOL "" FORCE)
set(OPUS_ENABLE_FLOAT_API            ON  CACHE BOOL "" FORCE)
set(OPUS_DRED                        OFF CACHE BOOL "" FORCE)
set(OPUS_OSCE                        OFF CACHE BOOL "" FORCE)

# Works around an upstream bug that breaks ARM builds when the DNN features are
# disabled -- see the patch script for the full explanation. The script is idempotent.
set(OPUS_ARM_RTCD_PATCH
    "${CMAKE_CURRENT_LIST_DIR}/third_party/patches/opus-arm-dnn-rtcd-guard.cmake")

# FETCHCONTENT_SOURCE_DIR_OPUS skips population entirely, and PATCH_COMMAND only runs
# as part of population -- so without this branch the documented offline path would
# silently drop the patch and fail to link both ARM ABIs with
# "undefined reference to compute_activation_c". Patch the checkout directly instead.
if(FETCHCONTENT_SOURCE_DIR_OPUS)
    message(STATUS
            "opus: using local checkout ${FETCHCONTENT_SOURCE_DIR_OPUS} "
            "-- applying the ARM RTCD guard to it in place")
    execute_process(
            COMMAND ${CMAKE_COMMAND}
                    -DOPUS_SRC=${FETCHCONTENT_SOURCE_DIR_OPUS}
                    -P "${OPUS_ARM_RTCD_PATCH}"
            RESULT_VARIABLE _opus_patch_result)
    if(NOT _opus_patch_result EQUAL 0)
        message(FATAL_ERROR "opus: ARM RTCD guard failed to apply (${_opus_patch_result})")
    endif()
endif()

FetchContent_Declare(
        opus
        GIT_REPOSITORY https://github.com/xiph/opus.git
        GIT_TAG        ${OPUS_GIT_TAG}
        GIT_SHALLOW    TRUE
        PATCH_COMMAND  ${CMAKE_COMMAND}
                       -DOPUS_SRC=<SOURCE_DIR>
                       -P "${OPUS_ARM_RTCD_PATCH}")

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

# Localise every symbol that came in from a static archive, i.e. all of libopus.
# Without this, statically linking libopus would still re-export its ~87 opus_*
# symbols from libeasyopus.so and leave the interposition hazard in place; the only
# thing that would have changed is which file they live in. The JNI entry points are
# unaffected -- they are compiled into this target, not pulled from an archive.
target_link_options(easyopus PRIVATE "-Wl,--exclude-libs,ALL")
