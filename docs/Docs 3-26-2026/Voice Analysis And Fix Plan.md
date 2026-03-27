Analysis Summary
What I Found
1. TTS Model Path Mismatch (Critical Issue)
The installed app has:

bin/data/voices/en_US-lessac-medium.onnx (wrong model format)
Missing: tokens.txt and espeak-ng-data/ folder
The code expects:

Path configured in config.json: voice_engine/models/tts/vits-piper-en_US-joe-medium
Required files: *.onnx, tokens.txt, espeak-ng-data/ (phonemization data)
The problem: Sherpa-ONNX TTS with Piper models requires the espeak-ng-data folder that contains phonemization rules. This is NOT the standard espeak-ng - it's a forked version bundled with the model. The code will fail silently or produce garbled audio because it can't phonemize text.

2. ASR Model Configuration Issue
The ASR code in voice_manager.cpp:66-72 looks for:

silero_vad.onnx - NOT present in the downloaded models
Zipformer models in sherpa-onnx-zipformer-en-2023-04-01/ subfolder
The download_asr_models.cmake only downloads the Zipformer models, not the VAD model.

3. Download Scripts Don't Exist
The CMake references:

voice_engine/scripts/00_download_sherpa.ps1 - doesn't exist
voice_engine/scripts/01_download_model.ps1 - doesn't exist
Instead, models are downloaded during CMake configure, but to wrong locations.

4. Wrong Model Download Location
download_piper_voices.cmake downloads to data/voices/ but config expects voice_engine/models/tts/.

Detailed Fix Plan
Phase 1: Fix TTS Model Download & Configuration
Step 1.1: Create TTS model download script
Create voice_engine/scripts/01_download_piper_model.ps1:

# Download the correct Sherpa-ONNX converted Piper model
$ErrorActionPreference = "Stop"

$ModelBase = "https://github.com/k2-fsa/sherpa-onnx/releases/download/tts-models"
$ModelName = "vits-piper-en_US-joe-medium"
$OutDir    = "voice_engine/models/tts"

New-Item -ItemType Directory -Force -Path $OutDir | Out-Null

$TarFile = "$OutDir\$ModelName.tar.bz2"

if (Test-Path "$OutDir\$ModelName\en_US-joe-medium.onnx") {
    Write-Host "Model already downloaded." -ForegroundColor Gray
    exit 0
}

Write-Host "Downloading $ModelName..." -ForegroundColor Cyan
Invoke-WebRequest -Uri "$ModelBase/$ModelName.tar.bz2" -OutFile $TarFile -UseBasicParsing

# Extract using 7-Zip or WSL
$SevenZip = "C:\Program Files\7-Zip\7z.exe"
if (Test-Path $SevenZip) {
    & $SevenZip x $TarFile -o"$OutDir\" -y | Out-Null
    $TarOnly = $TarFile -replace "\.bz2$", ""
    if (Test-Path $TarOnly) {
        & $SevenZip x $TarOnly -o"$OutDir\" -y | Out-Null
        Remove-Item $TarOnly -Force
    }
}
Remove-Item $TarFile -ErrorAction SilentlyContinue

Write-Host "Model ready at: $OutDir\$ModelName"
Step 1.2: Update config.json to use correct path
Change data/config/config.json:

"tts_model_dir": "voice_engine/models/tts/vits-piper-en_US-joe-medium"
Step 1.3: Add espeak-ng-data copy step to CMake
In main CMakeLists.txt, after copying Sherpa DLLs, also copy the espeak-ng-data folder:

# Copy espeak-ng-data next to the exe (required for TTS phonemization)
add_custom_command(TARGET DiscoFlightAssistant POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${JVE_MODEL_DIR}/espeak-ng-data"
        "$<TARGET_FILE_DIR:DiscoFlightAssistant>/espeak-ng-data"
)
Phase 2: Fix ASR Model Download
Step 2.1: Create VAD model download script
The silero_vad model needs to be downloaded separately. Create voice_engine/scripts/02_download_vad_model.ps1:

$ErrorActionPreference = "Stop"

$OutDir = "voice_engine/models/asr"
New-Item -ItemType Directory -Force -Path $OutDir | Out-Null

$VadUrl = "https://github.com/k2-fsa/sherpa-onnx/releases/download/asr-models/silero_vad.onnx"
$VadFile = "$OutDir/silero_vad.onnx"

if (Test-Path $VadFile) {
    Write-Host "VAD model already exists." -ForegroundColor Gray
    exit 0
}

Write-Host "Downloading Silero VAD model..." -ForegroundColor Cyan
Invoke-WebRequest -Uri $VadUrl -OutFile $VadFile -UseBasicParsing

Write-Host "VAD model ready at: $VadFile"
Step 2.2: Update download_asr_models.cmake to include VAD
Add to cmake/download_asr_models.cmake after the Zipformer section:

# Download silero_vad.onnx (required for VAD)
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
endif()
Phase 3: Fix Model Path Configuration
Step 3.1: Update voice_engine CMakeLists.txt
In voice_engine/CMakeLists.txt, fix the model path:

# Change from:
set(JVE_MODEL_DIR
    "${CMAKE_CURRENT_SOURCE_DIR}/models/tts/vits-piper-en_US-joe-medium"
    CACHE PATH "Path to the TTS model directory")

# To match config.json expected path:
set(JVE_MODEL_DIR
    "${CMAKE_SOURCE_DIR}/voice_engine/models/tts/vits-piper-en_US-joe-medium"
    CACHE PATH "Path to the TTS model directory")
Phase 4: Fix Installed Application
Step 4.1: Download and install correct TTS model to the installed app
The installed app at C:\Program Files\Disco Flight Assistant needs:

Download the correct TTS model package
Place in bin/data/ (or wherever the app looks for it)
Ensure espeak-ng-data is present
Step 4.2: Test TTS manually
Create a small test program or use the existing code to test TTS synthesis with the correct model.

Summary of Root Causes
TTS Model: Configured for vits-piper-en_US-joe-medium but wrong model (en_US-lessac-medium) was installed. This model lacks the critical espeak-ng-data folder required for phonemization.
ASR VAD: The silero_vad.onnx file was never downloaded, so VAD won't work.
Model Paths: Download scripts referenced in docs don't exist; CMake downloads go to wrong directories.