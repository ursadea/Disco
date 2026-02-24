# Disco Flight Assistant — Step-by-Step Plan to Working State

---

## Phase 1 · UI Window (Highest Priority — ~10 min)

These are the only steps needed to see the wxWidgets UI.

### 1.1 — Fix `Find-MSBuild` for VS 2026 Insiders

Open `scripts/setup_wxwidgets.ps1` and find the block that reads:
```
$vsInstallPath = & $vswhere `
    -latest `
    -products * `
    -requires Microsoft.Component.MSBuild `
    -property installationPath

if ([string]::IsNullOrWhiteSpace($vsInstallPath)) {
    throw @"
No Visual Studio installation found...
```

Replace it with:
```powershell
$vsInstallPath = & $vswhere `
    -latest -products * `
    -requires Microsoft.Component.MSBuild -property installationPath

if ([string]::IsNullOrWhiteSpace($vsInstallPath)) {
    # Fallback for VS 2026 Insiders — requires -prerelease
    $vsInstallPath = & $vswhere `
        -latest -prerelease -products * `
        -requires Microsoft.Component.MSBuild -property installationPath
}

if ([string]::IsNullOrWhiteSpace($vsInstallPath)) {
    throw "No Visual Studio with MSBuild found."
}
```

### 1.2 — Build wxWidgets (~8 min)

```powershell
cd C:\Users\conbe\DevProjects\repos\Disco
.\scripts\setup_wxwidgets.ps1
```

The script now auto-detects the source already in `third_party/` and builds `Release|x64` + `Debug|x64`. Expect output to show `✓ wxbase32u.lib` etc. in `third_party/lib/vc_x64_lib/`.

### 1.3 — Reconfigure CMake

```powershell
cmake -B out/build/x64-release -G Ninja -DCMAKE_BUILD_TYPE=Release
```

`cmake/wxwidgets.cmake` will find the libs in `third_party/lib/vc_x64_lib/` via the fallback path already in place and set `DISCO_WX_FOUND=TRUE`.

### 1.4 — Rebuild

```powershell
cmake --build out/build/x64-release
```

`DISCO_NO_WX` is no longer defined. `DiscoApp.cpp` is compiled. The binary is `/SUBSYSTEM:WINDOWS`.

### 1.5 — Launch

```powershell
.\out\build\x64-release\bin\DiscoFlightAssistant.exe
```

**Expected result:** 480×600 window, 4 tabs (Monitor / Checklist / Config / no Debug unless `--debug` passed), DCS dot red, Mic dot grey. Voice is silent (models not yet downloaded — non-fatal).

---

## Phase 2 · Voice Engine Runtime (~15 min)

These steps install Sherpa-ONNX so the app can speak and hear.

### 2.1 — Download Sherpa-ONNX DLLs

Requires 7-Zip. If not installed: `winget install 7zip.7zip`.

```powershell
cd C:\Users\conbe\DevProjects\repos\Disco\voice_engine
.\scripts\00_download_sherpa.ps1
```

DLLs go to `voice_engine/external/sherpa-onnx/lib/`. CMake's existing post-build step copies them next to the exe automatically on the next build.

### 2.2 — Write and run the TTS model download script

`voice_engine/scripts/01_download_tts_model.ps1` is currently empty. Add:

```powershell voice_engine/scripts/01_download_tts_model.ps1
$ErrorActionPreference = "Stop"
$Dir = "models\tts\vits-piper-en_US-joe-medium"
$Base = "https://huggingface.co/rhasspy/piper-voices/resolve/main/en/en_US/joe/medium"
if (Test-Path "$Dir\en_US-joe-medium.onnx") { Write-Host "Already present."; exit 0 }
New-Item -ItemType Directory -Force -Path $Dir | Out-Null
foreach ($f in @("en_US-joe-medium.onnx","en_US-joe-medium.onnx.json")) {
    Write-Host "Downloading $f..."
    Invoke-WebRequest -Uri "$Base/$f" -OutFile "$Dir\$f" -UseBasicParsing
}
Write-Host "Done." -ForegroundColor Green
```
```powershell
.\scripts\01_download_tts_model.ps1
```

### 2.3 — Write and run the ASR model download script

`voice_engine/scripts/02_download_asr_model.ps1` is currently empty. Add:

```powershell voice_engine/scripts/02_download_asr_model.ps1
$ErrorActionPreference = "Stop"
$Dir = "models\asr"
$ZDir = "$Dir\sherpa-onnx-zipformer-en-2023-04-01"
$VadUrl = "https://github.com/k2-fsa/sherpa-onnx/releases/download/asr-models/silero_vad.onnx"
$ZBase = "https://github.com/k2-fsa/sherpa-onnx/releases/download/asr-models/sherpa-onnx-zipformer-en-2023-04-01"
if (Test-Path "$ZDir\encoder-epoch-99-avg-1.int8.onnx") { Write-Host "Already present."; exit 0 }
New-Item -ItemType Directory -Force -Path $ZDir | Out-Null
Write-Host "Downloading Silero VAD..."
Invoke-WebRequest -Uri $VadUrl -OutFile "$Dir\silero_vad.onnx" -UseBasicParsing
foreach ($f in @("encoder-epoch-99-avg-1.int8.onnx","decoder-epoch-99-avg-1.int8.onnx",
                  "joiner-epoch-99-avg-1.int8.onnx","tokens.txt")) {
    Write-Host "Downloading $f..."
    Invoke-WebRequest -Uri "$ZBase/$f" -OutFile "$ZDir\$f" -UseBasicParsing
}
Write-Host "Done." -ForegroundColor Green
```
```powershell
.\scripts\02_download_asr_model.ps1
```

---

## Phase 3 · Config and Model Path Wiring (~5 min)

### 3.1 — Update `data/config/config.json`

Add the `voice` section with the correct model paths and fix the `mic_device_index` key:

```json
"voice": {
    "asr_model_dir": "voice_engine/models/asr",
    "tts_model_dir": "voice_engine/models/tts/vits-piper-en_US-joe-medium"
},
"audio": {
    ...existing fields...
    "mic_device_index": -1
}
```

### 3.2 — Fix model path resolution in `src/core/application.cpp`

In `InitializeSubsystems`, replace the two config reads with path-walking versions:

```cpp
// Walk up from exe dir to find repo root for relative model paths
auto resolveModelPath = [](const std::string& rel) -> std::string {
    namespace fs = std::filesystem;
    fs::path base = GetExecutableDir();
    for (int i = 0; i <= 6; ++i, base = base.parent_path()) {
        auto candidate = base / rel;
        if (fs::exists(candidate)) return candidate.string();
    }
    return rel; // VoiceManager will log the failure
};

const std::string asr_model_dir = resolveModelPath(
    config_->Get<std::string>("voice.asr_model_dir", "voice_engine/models/asr"));
const std::string tts_model_dir = resolveModelPath(
    config_->Get<std::string>("voice.tts_model_dir",
        "voice_engine/models/tts/vits-piper-en_US-joe-medium"));
const int mic_idx = config_->Get<int>("audio.mic_device_index", -1);
```

### 3.3 — Rebuild after config and code changes

```powershell
cmake --build out/build/x64-release
```

---

## Phase 4 · DCS Integration Testing

These steps require a running DCS World with DCS-BIOS installed.

### 4.1 — Install DCS-BIOS in DCS World

Follow the DCS-BIOS quickstart: https://github.com/DCS-Skunkworks/dcs-bios  
Default export address `239.255.50.10:5010` matches `config.json`.

### 4.2 — Test the connection

```powershell
.\out\build\x64-release\bin\DiscoFlightAssistant.exe --debug
```

- Load DCS World, spawn an F-4E or F-14B
- Monitor tab DCS dot should turn green within 5 seconds
- Aircraft name label should update (e.g. "F-4E-45MC")
- Debug tab BIOS Stream panel should show hex data scrolling

### 4.3 — Test voice commands via Debug tab

With DCS running and F-4E spawned, use the Debug tab Manual Command entry:

| Type this | Expected result |
|---|---|
| `gear down` | DCS gear handle animates, hear "Gear coming down." |
| `master arm on` | Master arm switch moves, hear "Master arm on. We're hot." |
| `rig for landing` | Multi-step sequence executes |
| `engine start checklist` | Checklist panel activates, hear preamble + first item |

---

## Phase 5 · Full Voice Pipeline Test (~30 min)

After models are downloaded and the rebuild is done:

### 5.1 — Verify mic is detected
Config tab should show your microphone in the dropdown populated by `ConfigPanel::PopulateMicDevices()`.

### 5.2 — Speak test commands
With DCS running and an F-4E spawned, test the full pipeline:
1. Say **"gear down"** → hear response, see gear move in DCS
2. Say **"rig for landing"** → hear multi-step sequence
3. Say **"engine start checklist"** → Checklist tab activates, hear first item, say **"check"** to advance
4. Speak complete gibberish → silence (not directed at Disco)
5. Say **"Disco, say again"** → hear "I didn't catch that. Say again?"

---

## Summary Checklist

```
Phase 1 — UI
  [ ] 1.1  Edit setup_wxwidgets.ps1: add -prerelease fallback to Find-MSBuild
  [ ] 1.2  Run .\scripts\setup_wxwidgets.ps1   (~8 min)
  [ ] 1.3  cmake -B out/build/x64-release -G Ninja -DCMAKE_BUILD_TYPE=Release
  [ ] 1.4  cmake --build out/build/x64-release
  [ ] 1.5  Launch exe — confirm 4-tab window appears

Phase 2 — Voice Engine
  [ ] 2.1  Run voice_engine\scripts\00_download_sherpa.ps1
  [ ] 2.2  Write + run voice_engine\scripts\01_download_tts_model.ps1
  [ ] 2.3  Write + run voice_engine\scripts\02_download_asr_model.ps1

Phase 3 — Config + Code
  [ ] 3.1  Update data/config/config.json (add voice.* keys, mic_device_index)
  [ ] 3.2  Edit application.cpp: resolveModelPath lambda (walk-up finder)
  [ ] 3.3  cmake --build out/build/x64-release

Phase 4 — DCS Integration
  [ ] 4.1  Install DCS-BIOS in DCS World
  [ ] 4.2  Launch with --debug, verify green DCS dot + aircraft name
  [ ] 4.3  Test commands via Debug tab Manual Command entry

Phase 5 — Full Voice
  [ ] 5.1  Verify mic appears in Config tab
  [ ] 5.2  Speak test commands end-to-end
```
