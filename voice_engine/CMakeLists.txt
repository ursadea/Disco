cmake_minimum_required(VERSION 3.20)
project(DiscoVoiceEngine VERSION 3.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(MSVC)
    add_compile_options(/utf-8)
endif()

# ============================================================================
# Sherpa-ONNX (prebuilt — zero compilation)
# ============================================================================
set(SHERPA_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/external/sherpa-onnx")

# The C API library — this is what you link against
set(SHERPA_LIB "${SHERPA_ROOT}/lib/sherpa-onnx-c-api.lib")
set(SHERPA_DLL "${SHERPA_ROOT}/lib/sherpa-onnx-c-api.dll")
set(SHERPA_INCLUDE "${SHERPA_ROOT}/include")

if(NOT EXISTS "${SHERPA_DLL}")
    message(FATAL_ERROR
        "Sherpa-ONNX not found at ${SHERPA_ROOT}\n"
        "Run: voice_engine/scripts/00_download_sherpa.ps1")
endif()

message(STATUS "Sherpa-ONNX: ${SHERPA_ROOT}")

# Collect ALL DLLs — they all need to be next to the executable
file(GLOB SHERPA_ALL_DLLS "${SHERPA_ROOT}/lib/*.dll")

# ============================================================================
# Model path (used as a compile-time default; can override at runtime)
# ============================================================================
set(JVE_MODEL_DIR
    "${CMAKE_CURRENT_SOURCE_DIR}/models/tts/vits-piper-en_US-joe-medium"
    CACHE PATH "Path to the TTS model directory")

# ============================================================================
# miniaudio (Header-only)
# ============================================================================
set(MINIAUDIO_INCLUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/external/miniaudio")

# ============================================================================
# DiscoVoiceEngine library
# ============================================================================
add_library(disco_voice_engine STATIC
    src/disco_tts.cpp
    src/disco_asr.cpp
    # Note: Commented out old implementations to avoid conflicts
    # src/espeak_phonemizer.cpp
    # src/pure_onnx_tts.cpp
    # src/phoneme_map_loader.cpp
    # src/utf8_utils.cpp
)

target_include_directories(disco_voice_engine PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
    "${SHERPA_INCLUDE}"
    "${MINIAUDIO_INCLUDE_DIR}"
)

target_link_libraries(disco_voice_engine PUBLIC "${SHERPA_LIB}")

# Copy ALL Sherpa DLLs next to the library output
foreach(dll IN LISTS SHERPA_ALL_DLLS)
    add_custom_command(TARGET disco_voice_engine POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${dll}" "$<TARGET_FILE_DIR:disco_voice_engine>"
        COMMENT "Copying ${dll}"
    )
endforeach()

# ============================================================================
# Test executable
# ============================================================================
add_executable(test_tts tests/test_tts.cpp)
target_link_libraries(test_tts PRIVATE disco_voice_engine)

foreach(dll IN LISTS SHERPA_ALL_DLLS)
    add_custom_command(TARGET test_tts POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${dll}" "$<TARGET_FILE_DIR:test_tts>"
        COMMENT "Copying ${dll}"
    )
endforeach()

# Copy espeak-ng-data next to the test executable so relative paths work
add_custom_command(TARGET test_tts POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${JVE_MODEL_DIR}/espeak-ng-data"
        "$<TARGET_FILE_DIR:test_tts>/espeak-ng-data"
)

# ============================================================================
# Test ASR executable
# ============================================================================
set(ASR_MODEL_DIR "${CMAKE_CURRENT_SOURCE_DIR}/models/asr")
set(ZIPFORMER_DIR "${ASR_MODEL_DIR}/sherpa-onnx-zipformer-en-2023-04-01")

add_executable(test_asr tests/test_asr.cpp)
target_link_libraries(test_asr PRIVATE disco_voice_engine)

# Copy all Sherpa DLLs
foreach(dll IN LISTS SHERPA_ALL_DLLS)
    add_custom_command(TARGET test_asr POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${dll}" "$<TARGET_FILE_DIR:test_asr>"
        COMMENT "Copying ${dll}"
    )
endforeach()

# Copy VAD and Zipformer files next to test_asr.exe
add_custom_command(TARGET test_asr POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${ASR_MODEL_DIR}/silero_vad.onnx"
        "$<TARGET_FILE_DIR:test_asr>/silero_vad.onnx"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${ZIPFORMER_DIR}"
        "$<TARGET_FILE_DIR:test_asr>/zipformer"
)

# ============================================================================
# End-to-End Voice Test (ASR + TTS Interactive)
# ============================================================================
add_executable(test_e2e_voice tests/test_e2e_voice.cpp)
target_link_libraries(test_e2e_voice PRIVATE disco_voice_engine)

# Copy all Sherpa DLLs
foreach(dll IN LISTS SHERPA_ALL_DLLS)
    add_custom_command(TARGET test_e2e_voice POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${dll}" "$<TARGET_FILE_DIR:test_e2e_voice>"
        COMMENT "Copying ${dll}"
    )
endforeach()

# Copy VAD and Zipformer files for ASR
add_custom_command(TARGET test_e2e_voice POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${ASR_MODEL_DIR}/silero_vad.onnx"
        "$<TARGET_FILE_DIR:test_e2e_voice>/silero_vad.onnx"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${ZIPFORMER_DIR}"
        "$<TARGET_FILE_DIR:test_e2e_voice>/zipformer"
)

# Copy espeak-ng-data for TTS
add_custom_command(TARGET test_e2e_voice POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${JVE_MODEL_DIR}/espeak-ng-data"
        "$<TARGET_FILE_DIR:test_e2e_voice>/espeak-ng-data"
)
