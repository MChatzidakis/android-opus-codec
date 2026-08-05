# Patch for an upstream libopus bug affecting ARM builds with the DNN features off.
#
# opus's CMakeLists.txt adds the base DNN sources (dnn/nnet.c and friends, which
# define compute_activation_c / compute_conv2d_c) only when one of DEEP_PLC, DRED
# or OSCE is enabled:
#
#     if (OPUS_DEEP_PLC OR OPUS_DRED OR OPUS_OSCE)   # sets OPUS_DNN
#
# and it correctly guards the NEON DNN kernels behind that same OPUS_DNN. But the
# ARM run-time-CPU-detection group is added unconditionally:
#
#     add_sources_group(opus lpcnet ${dnn_sources_arm_rtcd})   # dnn/arm/arm_dnn_map.c
#
# arm_dnn_map.c is nothing but the RTCD dispatch table for those kernels, so on
# ARM with DNN disabled it compiles and then fails to link:
#
#     arm_dnn_map.c: undefined reference to 'compute_activation_c'
#     arm_dnn_map.c: undefined reference to 'compute_activation_neon'
#     arm_dnn_map.c: undefined reference to 'compute_conv2d_c'
#     arm_dnn_map.c: undefined reference to 'compute_conv2d_neon'
#
# This adds the missing `if(OPUS_DNN)` guard. OPUS_DNN is already set well above
# the line being patched, so the guard evaluates correctly.
#
# The alternative fixes were both worse: OPUS_DISABLE_INTRINSICS=ON would throw
# away NEON for celt/silk too, and enabling DEEP_PLC would pull in a downloaded
# DNN model blob (opus does not ship the weights in-tree) that a plain
# encode/decode wrapper has no use for.
#
# Revisit when bumping OPUS_GIT_TAG: if upstream has fixed this, drop the patch.

if(NOT DEFINED OPUS_SRC)
    message(FATAL_ERROR "OPUS_SRC must be set (-DOPUS_SRC=<opus source dir>)")
endif()

set(_cmakelists "${OPUS_SRC}/CMakeLists.txt")

if(NOT EXISTS "${_cmakelists}")
    message(FATAL_ERROR "Cannot patch: ${_cmakelists} does not exist")
endif()

file(READ "${_cmakelists}" _contents)

set(_marker "# android-opus-codec: guarded ARM DNN RTCD")

# Idempotent: FetchContent only re-runs PATCH_COMMAND on a fresh populate, but a
# second application would silently double-wrap, so bail out if already patched.
string(FIND "${_contents}" "${_marker}" _already)
if(NOT _already EQUAL -1)
    message(STATUS "opus ARM DNN RTCD guard already applied")
    return()
endif()

set(_needle [==[        add_sources_group(opus lpcnet ${dnn_sources_arm_rtcd})]==])

string(FIND "${_contents}" "${_needle}" _found)
if(_found EQUAL -1)
    message(FATAL_ERROR
            "Cannot patch opus: expected ARM DNN RTCD line not found in "
            "${_cmakelists}. Upstream has likely changed this code -- verify "
            "whether the bug still exists and update or remove this patch.")
endif()

set(_replacement [==[        # android-opus-codec: guarded ARM DNN RTCD
        if(OPUS_DNN)
          add_sources_group(opus lpcnet ${dnn_sources_arm_rtcd})
        endif()]==])

string(REPLACE "${_needle}" "${_replacement}" _contents "${_contents}")
file(WRITE "${_cmakelists}" "${_contents}")

message(STATUS "Applied opus ARM DNN RTCD guard to ${_cmakelists}")
