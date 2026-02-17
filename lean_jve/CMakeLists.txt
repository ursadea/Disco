cmake_minimum_required(VERSION 3.20)
project(LeanJVE VERSION 1.0.0 LANGUAGES CXX)

# C++20 required (matches parent project)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Build type
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

# ==============================================================================
# Find ONNX Runtime (Prebuilt)
# ==============================================================================
set(ONNXRUNTIME_ROOT "${CMAKE_SOURCE_DIR}/external/onnxruntime/onnxruntime-win-x64-1.17.0")

if(NOT EXISTS "${ONNXRUNTIME_ROOT}")
    message(FATAL_ERROR "ONNX Runtime not found. Run scripts/download_dependencies.py")
endif()

set(ONNXRUNTIME_INCLUDE_DIR "${ONNXRUNTIME_ROOT}/include")
set(ONNXRUNTIME_LIB_DIR "${ONNXRUNTIME_ROOT}/lib")
set(ONNXRUNTIME_DLL "${ONNXRUNTIME_ROOT}/lib/onnxruntime.dll")

message(STATUS "ONNX Runtime: ${ONNXRUNTIME_ROOT}")

# ==============================================================================
# miniaudio (Header-only)
# ==============================================================================
set(MINIAUDIO_INCLUDE_DIR "${CMAKE_SOURCE_DIR}/external/miniaudio")

if(NOT EXISTS "${MINIAUDIO_INCLUDE_DIR}/miniaudio.h")
    message(FATAL_ERROR "miniaudio not found. Run scripts/download_dependencies.py")
endif()

# ==============================================================================
# Lean JVE Library
# ==============================================================================
add_library(lean_jve STATIC
    src/phonemizer.cpp
    src/piper_tts_engine.cpp
)

target_include_directories(lean_jve PUBLIC
    ${CMAKE_SOURCE_DIR}/include
    ${ONNXRUNTIME_INCLUDE_DIR}
    ${MINIAUDIO_INCLUDE_DIR}
)

target_link_libraries(lean_jve PUBLIC
    ${ONNXRUNTIME_LIB_DIR}/onnxruntime.lib
)

# Copy ONNX Runtime DLL to output directory
add_custom_command(TARGET lean_jve POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${ONNXRUNTIME_DLL}"
        "$<TARGET_FILE_DIR:lean_jve>"
    COMMENT "Copying onnxruntime.dll"
)

# ==============================================================================
# Tests
# ==============================================================================
enable_testing()

# Test TTS
add_executable(test_tts tests/test_tts.cpp)
target_link_libraries(test_tts lean_jve)

# Copy DLL for test
add_custom_command(TARGET test_tts POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${ONNXRUNTIME_DLL}"
        "$<TARGET_FILE_DIR:test_tts>"
)

add_test(NAME test_tts COMMAND test_tts)

message(STATUS "Lean JVE configuration complete")
