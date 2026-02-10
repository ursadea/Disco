# ========================================
# Jester Voice Control System
# Model and Voice Download
# ========================================

# This file handles automatic download of AI models and TTS voices
# Models are large files that should not be committed to Git

message(STATUS "========================================")
message(STATUS "Checking AI Models and Voices")
message(STATUS "========================================")

# Create directories
file(MAKE_DIRECTORY "${CMAKE_SOURCE_DIR}/data")
file(MAKE_DIRECTORY "${CMAKE_SOURCE_DIR}/data/models")
file(MAKE_DIRECTORY "${CMAKE_SOURCE_DIR}/data/voices")
file(MAKE_DIRECTORY "${CMAKE_SOURCE_DIR}/data/config")

# ========================================
# Future: Whisper ASR Model
# ========================================
if(JESTER_BUILD_ASR AND JESTER_DOWNLOAD_MODELS)
    message(STATUS "Checking Whisper ASR model...")
    
    set(WHISPER_MODEL_FILE "${CMAKE_SOURCE_DIR}/data/models/whisper-base.bin")
    
    if(NOT EXISTS ${WHISPER_MODEL_FILE})
        message(STATUS "  ⊘ Whisper model not found (will be downloaded when ASR is implemented)")
        
        # Future implementation:
        # set(WHISPER_MODEL_URL "https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-base.bin")
        # message(STATUS "  Downloading Whisper base model (74 MB)...")
        # file(DOWNLOAD 
        #     ${WHISPER_MODEL_URL}
        #     ${WHISPER_MODEL_FILE}
        #     SHOW_PROGRESS
        #     STATUS DOWNLOAD_STATUS
        #     TIMEOUT 600
        # )
    else()
        message(STATUS "  ✓ Whisper model found: ${WHISPER_MODEL_FILE}")
    endif()
endif()

# ========================================
# Future: Piper TTS Voice
# ========================================
if(JESTER_BUILD_TTS AND JESTER_DOWNLOAD_MODELS)
    message(STATUS "Checking Piper TTS voice...")
    
    set(PIPER_VOICE_FILE "${CMAKE_SOURCE_DIR}/data/voices/en_US-lessac-medium.onnx")
    
    if(NOT EXISTS ${PIPER_VOICE_FILE})
        message(STATUS "  ⊘ Piper voice not found (will be downloaded when TTS is implemented)")
        
        # Future implementation:
        # set(PIPER_VOICE_URL "https://huggingface.co/rhasspy/piper-voices/resolve/main/en/en_US/lessac/medium/en_US-lessac-medium.onnx")
        # set(PIPER_CONFIG_URL "https://huggingface.co/rhasspy/piper-voices/resolve/main/en/en_US/lessac/medium/en_US-lessac-medium.onnx.json")
        # message(STATUS "  Downloading Piper TTS voice (18 MB)...")
        # file(DOWNLOAD 
        #     ${PIPER_VOICE_URL}
        #     ${PIPER_VOICE_FILE}
        #     SHOW_PROGRESS
        #     STATUS DOWNLOAD_STATUS
        #     TIMEOUT 300
        # )
    else()
        message(STATUS "  ✓ Piper voice found: ${PIPER_VOICE_FILE}")
    endif()
endif()

# Create .gitignore in data directories to prevent committing large files
file(WRITE "${CMAKE_SOURCE_DIR}/data/models/.gitignore" 
"# Ignore all model files (they're auto-downloaded)
*.bin
*.onnx
*.pt
*.pth
!.gitignore
")

file(WRITE "${CMAKE_SOURCE_DIR}/data/voices/.gitignore"
"# Ignore all voice files (they're auto-downloaded)
*.onnx
*.json
!.gitignore
")

message(STATUS "========================================")
message(STATUS "Model check complete")
message(STATUS "========================================")
