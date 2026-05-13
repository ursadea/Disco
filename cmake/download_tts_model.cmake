# ========================================
# TTS Model Downloader for Disco
# Downloads the Sherpa-ONNX Piper TTS model (vits-piper-en_US-joe-medium)
# ========================================
#
# This script downloads and extracts the Piper TTS model from sherpa-onnx
# releases. The model is required for text-to-speech synthesis.
#
# Expected files after extraction:
#   voice_engine/models/tts/vits-piper-en_US-joe-medium/
#   ├── en_US-joe-medium.onnx
#   ├── en_US-joe-medium.onnx.json
#   ├── tokens.txt
#   └── espeak-ng-data/
#
# If the download fails, the build will continue but TTS will not function
# at runtime until the model is manually installed.
# ========================================

set(TTS_MODEL_NAME "vits-piper-en_US-joe-medium")
set(TTS_MODEL_URL "https://github.com/k2-fsa/sherpa-onnx/releases/download/tts-models/${TTS_MODEL_NAME}.tar.bz2")
set(TTS_MODEL_TAR "${CMAKE_BINARY_DIR}/${TTS_MODEL_NAME}.tar.bz2")
set(TTS_DEST_DIR "${CMAKE_SOURCE_DIR}/voice_engine/models/tts")
set(TTS_MODEL_DIR "${TTS_DEST_DIR}/${TTS_MODEL_NAME}")

# Create destination directory
file(MAKE_DIRECTORY "${TTS_DEST_DIR}")

message(STATUS "")
message(STATUS "Checking Piper TTS model...")

if(IS_DIRECTORY "${TTS_MODEL_DIR}")
    message(STATUS "  ✓ TTS model already present: ${TTS_MODEL_DIR}")
else()
    message(STATUS "  TTS model not found — downloading from:")
    message(STATUS "    ${TTS_MODEL_URL}")

    # Download the tar.bz2 if not already cached
    if(NOT EXISTS "${TTS_MODEL_TAR}")
        message(STATUS "  Downloading TTS model (~60 MB)...")
        file(DOWNLOAD
            "${TTS_MODEL_URL}"
            "${TTS_MODEL_TAR}"
            SHOW_PROGRESS
            STATUS download_status
            TIMEOUT 300
        )
        list(GET download_status 0 status_code)
        list(GET download_status 1 status_message)
        if(NOT status_code EQUAL 0)
            message(WARNING "TTS model download failed: ${status_message}")
            message(WARNING "  URL: ${TTS_MODEL_URL}")
            message(WARNING "  TTS will not be available until the model is present.")
            message(WARNING "  Run voice_engine/scripts/01_download_piper_model.ps1 manually.")
        else()
            message(STATUS "  ✓ Download complete")
        endif()
    else()
        message(STATUS "  ✓ TTS model tar already cached")
    endif()

    # Extract
    if(EXISTS "${TTS_MODEL_TAR}")
        message(STATUS "  Extracting TTS model...")
        execute_process(
            COMMAND ${CMAKE_COMMAND} -E tar xjf "${TTS_MODEL_TAR}"
            WORKING_DIRECTORY "${TTS_DEST_DIR}"
            RESULT_VARIABLE extract_result
            ERROR_QUIET
        )
        if(NOT extract_result EQUAL 0)
            message(WARNING "cmake -E tar extraction failed (exit ${extract_result}).")
            message(WARNING "  Please manually extract ${TTS_MODEL_TAR} into ${TTS_DEST_DIR}")
        else()
            message(STATUS "  ✓ Extraction complete")
            file(REMOVE "${TTS_MODEL_TAR}")
        endif()
    endif()

    # Final check
    if(IS_DIRECTORY "${TTS_MODEL_DIR}")
        message(STATUS "  ✓ TTS model ready at ${TTS_MODEL_DIR}")
    else()
        message(WARNING "  TTS model directory not found at ${TTS_MODEL_DIR}")
        message(WARNING "  Text-to-speech will not work until the model is installed.")
    endif()
endif()

message(STATUS "")
