# SPDX-License-Identifier: GPL-3.0-or-later
# LiveTrack-X/LiveTrack-RNNoise v0.0.1. Refuse empty, substituted or
# incomplete weights (including a Git LFS pointer) before compiling them.
if(NOT EXISTS "${INPUT}")
    message(FATAL_ERROR "Missing LiveTrack RNNoise V1 model: ${INPUT}")
endif()
file(SHA256 "${INPUT}" digest)
if(NOT digest STREQUAL "9d47341704189318a191c23890e5dbc9dc955cc45c09894ebcc08203f2e9b51a")
    message(FATAL_ERROR "Unexpected LiveTrack RNNoise V1 SHA-256: ${digest}")
endif()
file(READ "${INPUT}" hex HEX)
string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," bytes "${hex}")
file(WRITE "${OUTPUT}" "${bytes}\n")
