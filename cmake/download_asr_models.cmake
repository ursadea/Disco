# ========================================
# ASR Model Downloader for Disco
# Downloads Sherpa-ONNX Zipformer ASR models and VAD model
# ========================================
#
# This script downloads and extracts the Zipformer offline ASR model
# from sherpa-onnx releases. The model is required for speech recognition.
#
# Expected files after extraction:
#   voice_engine/models/asr/
#   ├── silero_vad.onnx                   <-- VAD model (downloaded separately)
#   └── sherpa-onnx-zipformer-en-2023-04-01/
#       ├── encoder-epoch-99-avg-1.int8.onnx
#       ├── decoder-epoch-99-avg-1.int8.onnx
#       ├── joiner-epoch-99-avg-1.int8.onnx
#       └── tokens.txt
#
# If the download fails, the build will continue but voice initialization
# will fail at runtime with a clear error message.
# ========================================

set(ASR_MODEL_URL "https://github.com/k2-fsa/sherpa-onnx/releases/download/asr-models/sherpa-onnx-zipformer-en-2023-04-01.tar.bz2")
set(ASR_MODEL_TAR "${CMAKE_BINARY_DIR}/sherpa-onnx-zipformer-en-2023-04-01.tar.bz2")
set(ASR_EXTRACT_DIR "${CMAKE_BINARY_DIR}/_asr_extract")
set(ASR_DEST_DIR "${CMAKE_SOURCE_DIR}/voice_engine/models/asr")

# Create target directories
file(MAKE_DIRECTORY "${ASR_DEST_DIR}")

# ========================================
# Download Silero VAD model (required for VAD)
# ========================================
set(VAD_MODEL_URL "https://github.com/k2-fsa/sherpa-onnx/releases/download/asr-models/silero_vad.onnx")
set(VAD_MODEL_FILE "${ASR_DEST_DIR}/silero_vad.onnx")

if(NOT EXISTS "${VAD_MODEL_FILE}")
    message(STATUS "  Downloading Silero VAD model...")
    file(DOWNLOAD
        "${VAD_MODEL_URL}"
        "${VAD_MODEL_FILE}"
        SHOW_PROGRESS
        STATUS download_status
        TIMEOUT 120
    )
    list(GET download_status 0 status_code)
    list(GET download_status 1 status_message)
    if(NOT status_code EQUAL 0)
        message(WARNING "VAD model download failed: ${status_message}")
    else()
        message(STATUS "  ✓ VAD model downloaded")
    endif()
else()
    message(STATUS "  ✓ VAD model already present")
endif()

# Check if ASR models already exist
if(IS_DIRECTORY "${ASR_DEST_DIR}/sherpa-onnx-zipformer-en-2023-04-01")
    message(STATUS "  ✓ ASR models already present in source tree")
else()
    message(STATUS "  ASR models not found — will download from ${ASR_MODEL_URL}")

    # Download if tar file not present
    if(NOT EXISTS "${ASR_MODEL_TAR}")
        message(STATUS "  Downloading ASR model (~180 MB)...")
        file(DOWNLOAD
            "${ASR_MODEL_URL}"
            "${ASR_MODEL_TAR}"
            SHOW_PROGRESS
            STATUS download_status
            TIMEOUT 600
        )
        list(GET download_status 0 status_code)
        list(GET download_status 1 status_message)
        if(NOT status_code EQUAL 0)
            message(WARNING "ASR model download failed: ${status_message}")
            message(WARNING "  URL: ${ASR_MODEL_URL}")
            message(WARNING "  Voice will not be available. You can manually download and extract.")
        else()
            message(STATUS "  ✓ Download complete")
        endif()
    else()
        message(STATUS "  ✓ ASR model tar file already exists")
    endif()

    # Extract if we have the tar and destination not already populated
    if(EXISTS "${ASR_MODEL_TAR}" AND NOT IS_DIRECTORY "${ASR_DEST_DIR}/sherpa-onnx-zipformer-en-2023-04-01")
        file(MAKE_DIRECTORY "${ASR_EXTRACT_DIR}")
        message(STATUS "  Extracting ASR model...")
        execute_process(
            COMMAND ${CMAKE_COMMAND} -E tar xjf "${ASR_MODEL_TAR}"
            WORKING_DIRECTORY "${ASR_EXTRACT_DIR}"
            RESULT_VARIABLE extract_result
            ERROR_QUIET
        )
        if(NOT extract_result EQUAL 0)
            message(WARNING "CMake tar extraction failed (exit ${extract_result}), trying system tar...")
            execute_process(
                COMMAND tar xjf "${ASR_MODEL_TAR}"
                WORKING_DIRECTORY "${ASR_EXTRACT_DIR}"
                RESULT_VARIABLE extract_result2
                ERROR_QUIET
            )
            if(NOT extract_result2 EQUAL 0)
                message(WARNING "System tar also failed. Archive may be corrupt.")
                message(WARNING "Please manually extract to voice_engine/models/asr/")
            endif()
        endif()

        # Move extracted contents to destination
        if(IS_DIRECTORY "${ASR_EXTRACT_DIR}")
            file(GLOB extracted_contents "${ASR_EXTRACT_DIR}/*")
            foreach(item IN LISTS extracted_contents)
                get_filename_component(name "${item}" NAME)
                if(IS_DIRECTORY "${item}")
                    file(COPY "${item}" DESTINATION "${ASR_DEST_DIR}")
                    message(STATUS "    Copied: ${name}/")
                else()
                    file(COPY "${item}" DESTINATION "${ASR_DEST_DIR}")
                    message(STATUS "    Copied: ${name}")
                endif()
            endforeach()
            file(REMOVE_RECURSE "${ASR_EXTRACT_DIR}")
        endif()
    endif()
endif()

# Final check
if(IS_DIRECTORY "${ASR_DEST_DIR}/sherpa-onnx-zipformer-en-2023-04-01")
    message(STATUS "  ✓ ASR models ready at ${ASR_DEST_DIR}")
else()
    message(WARNING "  ASR models not found at ${ASR_DEST_DIR}")
    message(WARNING "  Voice recognition will not work until models are present.")
endif()
