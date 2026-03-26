# ========================================
# Piper Voice Model Downloader
# Downloads ONNX voice models + TTS runtime data
# ========================================
#
# The sherpa-onnx project distributes complete Piper TTS bundles from
# GitHub releases that include the ONNX model, tokens.txt, and
# espeak-ng-data/.  The raw HuggingFace piper-voices repo only has
# .onnx and .onnx.json — it is missing tokens.txt and espeak-ng-data
# which are required by sherpa-onnx's VITS/Piper TTS engine.
#
# Strategy:
#   1. Download the sherpa-onnx bundle (.tar.bz2)
#   2. Extract tokens.txt and espeak-ng-data/ into the model directory
#   3. Copy the ONNX model (overwrite if newer)
#   4. Keep .onnx.json from HuggingFace (metadata, not in sherpa bundle)
# ========================================

set(SHERPA_TTS_BASE_URL "https://github.com/k2-fsa/sherpa-onnx/releases/download/tts-models")
set(PIPER_HF_BASE_URL "https://huggingface.co/rhasspy/piper-voices/resolve/main")

# Function to download and prepare a complete Piper TTS voice directory
function(download_piper_voice voice_name huggingface_path sherpa_bundle_name)
    set(MODEL_DIR "${CMAKE_SOURCE_DIR}/data/voices/${voice_name}")
    set(ONNX_FILE "${MODEL_DIR}/${voice_name}.onnx")
    set(TOKENS_FILE "${MODEL_DIR}/tokens.txt")
    set(ESPEAK_DIR "${MODEL_DIR}/espeak-ng-data")
    set(CONFIG_FILE "${CMAKE_SOURCE_DIR}/data/voices/${voice_name}.onnx.json")
    set(BUNDLE_FILE "${CMAKE_BINARY_DIR}/${sherpa_bundle_name}.tar.bz2")
    set(EXTRACT_DIR "${CMAKE_BINARY_DIR}/_sherpa_tts_extract")

    # Create model directory
    file(MAKE_DIRECTORY "${MODEL_DIR}")

    # ── Step 1: Download sherpa-onnx bundle (contains model + tokens + espeak-ng-data) ──
    if(NOT EXISTS "${TOKENS_FILE}" OR NOT EXISTS "${ESPEAK_DIR}")
        if(NOT EXISTS "${BUNDLE_FILE}")
            message(STATUS "Downloading sherpa-onnx TTS bundle: ${sherpa_bundle_name}.tar.bz2...")
            file(DOWNLOAD
                "${SHERPA_TTS_BASE_URL}/${sherpa_bundle_name}.tar.bz2"
                "${BUNDLE_FILE}"
                SHOW_PROGRESS
                STATUS download_status
                TIMEOUT 600
            )

            list(GET download_status 0 status_code)
            list(GET download_status 1 status_message)

            if(NOT status_code EQUAL 0)
                message(WARNING "Failed to download sherpa-onnx TTS bundle: ${status_message}")
                message(STATUS "  URL: ${SHERPA_TTS_BASE_URL}/${sherpa_bundle_name}.tar.bz2")
                message(STATUS "  You can manually download and extract it.")
            else()
                message(STATUS "  ✓ Downloaded: ${sherpa_bundle_name}.tar.bz2")
            endif()
        else()
            message(STATUS "  ✓ Bundle already exists: ${sherpa_bundle_name}.tar.bz2")
        endif()

        # Extract bundle if download succeeded
        if(EXISTS "${BUNDLE_FILE}")
            file(MAKE_DIRECTORY "${EXTRACT_DIR}")
            message(STATUS "  Extracting sherpa-onnx TTS bundle...")
            execute_process(
                COMMAND ${CMAKE_COMMAND} -E tar xjf "${BUNDLE_FILE}"
                WORKING_DIRECTORY "${EXTRACT_DIR}"
                RESULT_VARIABLE extract_result
                ERROR_QUIET
            )

            if(NOT extract_result EQUAL 0)
                message(WARNING "Failed to extract sherpa-onnx TTS bundle (exit code: ${extract_result})")
                message(STATUS "  Trying with system tar command...")
                execute_process(
                    COMMAND tar xjf "${BUNDLE_FILE}"
                    WORKING_DIRECTORY "${EXTRACT_DIR}"
                    RESULT_VARIABLE extract_result2
                    ERROR_QUIET
                )
                if(NOT extract_result2 EQUAL 0)
                    message(WARNING "System tar also failed. Bundle may be corrupt.")
                endif()
            endif()

            # The bundle extracts to <extract_dir>/<sherpa_bundle_name>/...
            # Copy tokens.txt
            if(EXISTS "${EXTRACT_DIR}/${sherpa_bundle_name}/tokens.txt")
                file(COPY "${EXTRACT_DIR}/${sherpa_bundle_name}/tokens.txt"
                     DESTINATION "${MODEL_DIR}")
                message(STATUS "  ✓ Extracted: tokens.txt")
            elseif(NOT EXISTS "${TOKENS_FILE}")
                message(WARNING "tokens.txt not found in sherpa-onnx bundle")
            endif()

            # Copy espeak-ng-data directory
            if(IS_DIRECTORY "${EXTRACT_DIR}/${sherpa_bundle_name}/espeak-ng-data")
                file(COPY "${EXTRACT_DIR}/${sherpa_bundle_name}/espeak-ng-data"
                     DESTINATION "${MODEL_DIR}")
                message(STATUS "  ✓ Extracted: espeak-ng-data/")
            elseif(NOT EXISTS "${ESPEAK_DIR}")
                message(WARNING "espeak-ng-data/ not found in sherpa-onnx bundle")
            endif()

            # Copy ONNX model from bundle if not already present
            if(NOT EXISTS "${ONNX_FILE}")
                if(EXISTS "${EXTRACT_DIR}/${sherpa_bundle_name}/${voice_name}.onnx")
                    file(COPY "${EXTRACT_DIR}/${sherpa_bundle_name}/${voice_name}.onnx"
                         DESTINATION "${MODEL_DIR}")
                    message(STATUS "  ✓ Extracted: ${voice_name}.onnx")
                endif()
            endif()

            # Clean up extracted directory
            file(REMOVE_RECURSE "${EXTRACT_DIR}")
        endif()
    else()
        message(STATUS "  ✓ TTS runtime data present (tokens.txt + espeak-ng-data/)")
    endif()

    # ── Step 2: Download ONNX model from HuggingFace if not present ──
    if(NOT EXISTS "${ONNX_FILE}")
        message(STATUS "Downloading Piper voice model: ${voice_name}.onnx...")
        file(DOWNLOAD
            "${PIPER_HF_BASE_URL}/${huggingface_path}/${voice_name}.onnx"
            "${ONNX_FILE}"
            SHOW_PROGRESS
            STATUS download_status
            TIMEOUT 300
        )

        list(GET download_status 0 status_code)
        list(GET download_status 1 status_message)

        if(NOT status_code EQUAL 0)
            message(WARNING "Failed to download ${voice_name}.onnx: ${status_message}")
            message(STATUS "  URL: ${PIPER_HF_BASE_URL}/${huggingface_path}/${voice_name}.onnx")
        else()
            message(STATUS "  ✓ Downloaded: ${voice_name}.onnx")
        endif()
    else()
        message(STATUS "  ✓ Already exists: ${voice_name}.onnx")
    endif()

    # ── Step 3: Download JSON config from HuggingFace ──
    if(NOT EXISTS "${CONFIG_FILE}")
        message(STATUS "Downloading voice config: ${voice_name}.onnx.json...")
        file(DOWNLOAD
            "${PIPER_HF_BASE_URL}/${huggingface_path}/${voice_name}.onnx.json"
            "${CONFIG_FILE}"
            SHOW_PROGRESS
            STATUS download_status
            TIMEOUT 60
        )

        list(GET download_status 0 status_code)
        list(GET download_status 1 status_message)

        if(NOT status_code EQUAL 0)
            message(WARNING "Failed to download ${voice_name}.onnx.json: ${status_message}")
        else()
            message(STATUS "  ✓ Downloaded: ${voice_name}.onnx.json")
        endif()
    else()
        message(STATUS "  ✓ Already exists: ${voice_name}.onnx.json")
    endif()
endfunction()

# ========================================
# Download Default Voices
# ========================================

message(STATUS "")
message(STATUS "Checking Piper voice models...")
message(STATUS "")

# Download high-quality male voice (for Jester/RIO)
# Args: voice_name, huggingface_path, sherpa_bundle_name
download_piper_voice(
    "en_US-lessac-medium"
    "en/en_US/lessac/medium"
    "vits-piper-en_US-lessac-medium"
)

# Download female voice (optional, for variety)
# download_piper_voice("en_US-amy-medium" "en/en_US/amy/medium" "vits-piper-en_US-amy-medium")

# Download lighter/faster voice (optional, for performance)
# download_piper_voice("en_US-lessac-low" "en/en_US/lessac/low" "vits-piper-en_US-lessac-low")

message(STATUS "")
message(STATUS "Voice model check complete.")
message(STATUS "Models location: ${CMAKE_SOURCE_DIR}/data/voices/")
message(STATUS "")
