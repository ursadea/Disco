# ========================================
# Piper Voice Model Downloader
# Downloads ONNX voice models from Hugging Face
# ========================================

# Function to download a single Piper voice model
function(download_piper_voice voice_name voice_path)
    set(BASE_URL "https://huggingface.co/rhasspy/piper-voices/resolve/main")
    set(MODEL_FILE "${CMAKE_SOURCE_DIR}/data/voices/${voice_name}.onnx")
    set(CONFIG_FILE "${CMAKE_SOURCE_DIR}/data/voices/${voice_name}.onnx.json")
    
    # Create voices directory if it doesn't exist
    file(MAKE_DIRECTORY "${CMAKE_SOURCE_DIR}/data/voices")
    
    # Download ONNX model
    if(NOT EXISTS "${MODEL_FILE}")
        message(STATUS "Downloading Piper voice model: ${voice_name}...")
        file(DOWNLOAD 
            "${BASE_URL}/${voice_path}/${voice_name}.onnx"
            "${MODEL_FILE}"
            SHOW_PROGRESS
            STATUS download_status
            TIMEOUT 300
        )
        
        list(GET download_status 0 status_code)
        list(GET download_status 1 status_message)
        
        if(NOT status_code EQUAL 0)
            message(WARNING "Failed to download ${voice_name}.onnx: ${status_message}")
            message(STATUS "  URL: ${BASE_URL}/${voice_path}/${voice_name}.onnx")
            message(STATUS "  You can manually download it and place in: ${MODEL_FILE}")
        else()
            message(STATUS "  ✓ Downloaded: ${voice_name}.onnx")
        endif()
    else()
        message(STATUS "  ✓ Already exists: ${voice_name}.onnx")
    endif()
    
    # Download JSON config
    if(NOT EXISTS "${CONFIG_FILE}")
        message(STATUS "Downloading voice config: ${voice_name}.onnx.json...")
        file(DOWNLOAD 
            "${BASE_URL}/${voice_path}/${voice_name}.onnx.json"
            "${CONFIG_FILE}"
            SHOW_PROGRESS
            STATUS download_status
            TIMEOUT 60
        )
        
        list(GET download_status 0 status_code)
        list(GET download_status 1 status_message)
        
        if(NOT status_code EQUAL 0)
            message(WARNING "Failed to download ${voice_name}.onnx.json: ${status_message}")
            message(STATUS "  URL: ${BASE_URL}/${voice_path}/${voice_name}.onnx.json")
            message(STATUS "  You can manually download it and place in: ${CONFIG_FILE}")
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
download_piper_voice("en_US-lessac-medium" "en/en_US/lessac/medium")

# Download female voice (optional, for variety)
# download_piper_voice("en_US-amy-medium" "en/en_US/amy/medium")

# Download lighter/faster voice (optional, for performance)
# download_piper_voice("en_US-lessac-low" "en/en_US/lessac/low")

message(STATUS "")
message(STATUS "Voice model check complete.")
message(STATUS "Models location: ${CMAKE_SOURCE_DIR}/data/voices/")
message(STATUS "")
