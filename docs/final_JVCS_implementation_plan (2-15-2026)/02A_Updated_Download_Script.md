# Updated Download Script with eSpeak-ng

## Replace Section in Document 02: Step 2

This replaces the download script in **Document 02 - Step 2: Create Download Script**

---

**File: `lean_jve/scripts/download_dependencies.ps1`**

```powershell
Write-Host "================================" -ForegroundColor Cyan
Write-Host "Lean JVE Dependency Downloader" -ForegroundColor Cyan
Write-Host "================================" -ForegroundColor Cyan
Write-Host ""

# Function to download with progress
function Download-File {
    param (
        [string]$Url,
        [string]$Output,
        [string]$Description
    )
    
    Write-Host "Downloading $Description..." -ForegroundColor Yellow
    
    try {
        $ProgressPreference = 'SilentlyContinue'
        Invoke-WebRequest -Uri $Url -OutFile $Output -UseBasicParsing
        $ProgressPreference = 'Continue'
        Write-Host "  ✓ Downloaded successfully" -ForegroundColor Green
        return $true
    }
    catch {
        Write-Host "  ✗ Download failed: $_" -ForegroundColor Red
        return $false
    }
}

# Create directories
$dirs = @(
    "external/espeak-ng",
    "external/miniaudio",
    "models/asr",
    "models/vad"
)

foreach ($dir in $dirs) {
    New-Item -ItemType Directory -Force -Path $dir | Out-Null
}

# ============================================================================
# 1. eSpeak-ng (Windows DLL + Data)
# ============================================================================
Write-Host "[1/4] eSpeak-ng TTS" -ForegroundColor Cyan

$ESpeakVersion = "1.51"
$ESpeakUrl = "https://github.com/espeak-ng/espeak-ng/releases/download/$ESpeakVersion/espeak-ng-X64.msi"
$ESpeakMsi = "external/espeak-ng/espeak-ng.msi"
$ESpeakDir = "external/espeak-ng"

if (Test-Path "$ESpeakDir/libespeak-ng.dll") {
    Write-Host "  Already exists, skipping" -ForegroundColor Gray
} else {
    Write-Host "  Downloading eSpeak-ng Windows installer..." -ForegroundColor Yellow
    
    # Download MSI
    if (Download-File $ESpeakUrl $ESpeakMsi "eSpeak-ng MSI") {
        Write-Host "  Extracting DLL and data..." -ForegroundColor Yellow
        
        # Extract MSI using msiexec
        $ExtractPath = "$ESpeakDir/extracted"
        New-Item -ItemType Directory -Force -Path $ExtractPath | Out-Null
        
        # Use lessmsi if available, otherwise manual extraction
        $LessmsiUrl = "https://github.com/activescott/lessmsi/releases/download/v1.10.0/lessmsi-v1.10.0.zip"
        $LessmsiZip = "external/lessmsi.zip"
        
        if (!(Test-Path "external/lessmsi/lessmsi.exe")) {
            Download-File $LessmsiUrl $LessmsiZip "lessmsi tool" | Out-Null
            Expand-Archive -Path $LessmsiZip -DestinationPath "external/lessmsi" -Force
            Remove-Item $LessmsiZip
        }
        
        # Extract MSI
        & "external/lessmsi/lessmsi.exe" x $ESpeakMsi "$ExtractPath/"
        
        # Copy DLL
        Copy-Item "$ExtractPath/SourceDir/Program Files/eSpeak NG/libespeak-ng.dll" "$ESpeakDir/" -Force
        
        # Copy data folder
        Copy-Item "$ExtractPath/SourceDir/Program Files/eSpeak NG/espeak-ng-data" "$ESpeakDir/" -Recurse -Force
        
        # Copy header file
        New-Item -ItemType Directory -Force -Path "$ESpeakDir/include/espeak-ng" | Out-Null
        Copy-Item "$ExtractPath/SourceDir/Program Files/eSpeak NG/include/espeak-ng/speak_lib.h" "$ESpeakDir/include/espeak-ng/" -Force
        
        # Create import library using lib.exe
        Write-Host "  Creating import library..." -ForegroundColor Yellow
        
        # Check if we have Visual Studio dev tools
        $VsWhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
        if (Test-Path $VsWhere) {
            $VsPath = & $VsWhere -latest -property installationPath
            $LibExe = "$VsPath\VC\Tools\MSVC\*\bin\Hostx64\x64\lib.exe" | Get-Item | Select-Object -First 1
            
            if ($LibExe) {
                # Create .def file
                $DefContent = @"
LIBRARY libespeak-ng
EXPORTS
    espeak_Initialize
    espeak_Terminate
    espeak_Synth
    espeak_Synchronize
    espeak_SetVoiceByName
    espeak_ListVoices
    espeak_SetParameter
    espeak_SetSynthCallback
    espeak_TextToPhonemes
"@
                $DefContent | Out-File -FilePath "$ESpeakDir/libespeak-ng.def" -Encoding ASCII
                
                # Create .lib using lib.exe
                Push-Location $ESpeakDir
                & $LibExe /def:libespeak-ng.def /out:libespeak-ng.lib /machine:x64
                Pop-Location
                
                Write-Host "  ✓ Import library created" -ForegroundColor Green
            }
        }
        
        # Cleanup
        Remove-Item -Recurse -Force $ExtractPath
        Remove-Item $ESpeakMsi
        
        Write-Host "  ✓ eSpeak-ng installed" -ForegroundColor Green
    }
}

# ============================================================================
# 2. miniaudio (Header-only)
# ============================================================================
Write-Host "[2/4] miniaudio" -ForegroundColor Cyan

$MiniaudioUrl = "https://raw.githubusercontent.com/mackron/miniaudio/master/miniaudio.h"
$MiniaudioPath = "external/miniaudio/miniaudio.h"

if (Test-Path $MiniaudioPath) {
    Write-Host "  Already exists, skipping" -ForegroundColor Gray
} else {
    Download-File $MiniaudioUrl $MiniaudioPath "miniaudio header" | Out-Null
}

# ============================================================================
# 3. ASR Model (Whisper) - For Day 2
# ============================================================================
Write-Host "[3/4] ASR Model (Vosk)" -ForegroundColor Cyan

$VoskUrl = "https://alphacephei.com/vosk/models/vosk-model-small-en-us-0.15.zip"
$VoskZip = "models/asr/vosk-model.zip"
$VoskDir = "models/asr/vosk-model"

if (Test-Path $VoskDir) {
    Write-Host "  Already exists, skipping" -ForegroundColor Gray
} else {
    if (Download-File $VoskUrl $VoskZip "Vosk ASR model (50MB)") {
        Write-Host "  Extracting..." -ForegroundColor Yellow
        Expand-Archive -Path $VoskZip -DestinationPath "models/asr" -Force
        Rename-Item "models/asr/vosk-model-small-en-us-0.15" $VoskDir
        Remove-Item $VoskZip
        Write-Host "  ✓ Vosk model extracted" -ForegroundColor Green
    }
}

# ============================================================================
# 4. Vosk Library
# ============================================================================
Write-Host "[4/4] Vosk ASR Library" -ForegroundColor Cyan

$VoskLibUrl = "https://github.com/alphacep/vosk-api/releases/download/v0.3.45/vosk-win64-0.3.45.zip"
$VoskLibZip = "external/vosk-lib.zip"
$VoskLibDir = "external/vosk"

if (Test-Path "$VoskLibDir/libvosk.dll") {
    Write-Host "  Already exists, skipping" -ForegroundColor Gray
} else {
    if (Download-File $VoskLibUrl $VoskLibZip "Vosk library") {
        Write-Host "  Extracting..." -ForegroundColor Yellow
        Expand-Archive -Path $VoskLibZip -DestinationPath $VoskLibDir -Force
        Remove-Item $VoskLibZip
        Write-Host "  ✓ Vosk library extracted" -ForegroundColor Green
    }
}

Write-Host ""
Write-Host "================================" -ForegroundColor Green
Write-Host "All dependencies downloaded!" -ForegroundColor Green
Write-Host "================================" -ForegroundColor Green
Write-Host ""

# Verify structure
Write-Host "Verifying installation..." -ForegroundColor Cyan
$checks = @{
    "eSpeak-ng DLL" = "external/espeak-ng/libespeak-ng.dll"
    "eSpeak-ng Data" = "external/espeak-ng/espeak-ng-data"
    "eSpeak-ng Header" = "external/espeak-ng/include/espeak-ng/speak_lib.h"
    "miniaudio" = "external/miniaudio/miniaudio.h"
    "Vosk Model" = "models/asr/vosk-model/am/final.mdl"
    "Vosk Library" = "external/vosk/libvosk.dll"
}

$allGood = $true
foreach ($check in $checks.GetEnumerator()) {
    if (Test-Path $check.Value) {
        Write-Host "  ✓ $($check.Key)" -ForegroundColor Green
    } else {
        Write-Host "  ✗ $($check.Key) - Missing: $($check.Value)" -ForegroundColor Red
        $allGood = $false
    }
}

Write-Host ""
if ($allGood) {
    Write-Host "✓ All dependencies verified!" -ForegroundColor Green
    Write-Host ""
    Write-Host "Next steps:" -ForegroundColor Cyan
    Write-Host "1. cmake -B build -G 'Visual Studio 17 2022' -A x64"
    Write-Host "2. cmake --build build --config Release"
    Write-Host "3. .\build\Release\test_tts.exe"
} else {
    Write-Host "⚠ Some dependencies missing. Please check errors above." -ForegroundColor Yellow
}

Write-Host ""
Write-Host "Total size: ~60MB" -ForegroundColor Cyan
```

---

## What Changed

1. **Removed**: Piper TTS model download
2. **Removed**: ONNX Runtime download
3. **Added**: eSpeak-ng MSI download and extraction
4. **Added**: Import library generation for MSVC linking
5. **Added**: Vosk ASR (for Day 2 - ASR implementation)
6. **Added**: Verification checks

## Directory Structure After Download

```
lean_jve/
├── external/
│   ├── espeak-ng/
│   │   ├── libespeak-ng.dll          ← TTS engine
│   │   ├── libespeak-ng.lib          ← Import library
│   │   ├── espeak-ng-data/           ← Language data (~2MB for English)
│   │   └── include/espeak-ng/
│   │       └── speak_lib.h           ← Header file
│   ├── miniaudio/
│   │   └── miniaudio.h
│   └── vosk/
│       ├── libvosk.dll
│       └── vosk/
│           └── vosk_api.h
└── models/
    └── asr/
        └── vosk-model/               ← ASR model
```

## Notes

- **lessmsi tool**: Used to extract MSI without installing
- **Import library**: Created automatically using Visual Studio's `lib.exe`
- **Data folder**: ~12MB total, but only ~2MB needed for English
- **Total download**: ~60MB (vs 300MB with Piper+ONNX)

## Fallback: Manual Download

If script fails, download manually:

1. Download: https://github.com/espeak-ng/espeak-ng/releases/download/1.51/espeak-ng-X64.msi
2. Install eSpeak-ng
3. Copy from `C:\Program Files\eSpeak NG\`:
   - `libespeak-ng.dll` → `lean_jve/external/espeak-ng/`
   - `espeak-ng-data/` → `lean_jve/external/espeak-ng/`
   - `include/espeak-ng/speak_lib.h` → `lean_jve/external/espeak-ng/include/espeak-ng/`
4. Create import lib (or use DLL directly with `__declspec(dllimport)`)
