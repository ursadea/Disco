# 01: Setup and Prerequisites
## Complete Development Environment Configuration

**Document:** 01 of 09  
**Phase:** 0 (Foundation)  
**Estimated Time:** 2-3 hours  
**Prerequisites:** None (this is the starting point!)

---

## 🎯 Goals

By the end of this document, you will have:
- ✅ All required tools installed and verified
- ✅ Project directory structure created
- ✅ CMake build system configured
- ✅ First successful build completed
- ✅ Current codebase understood

---

## 📋 Prerequisites Checklist

### System Requirements

**Operating System:**
- Windows 11 (preferred) or Windows 10 (64-bit)
- At least 16GB RAM (8GB minimum)
- 10GB free disk space
- SSD strongly recommended for build performance

**Hardware:**
- Microphone (USB or built-in)
- Speakers or headphones
- Optional: GPU for future acceleration

---

## 🔧 Tool Installation

### Step 1: Visual Studio 2022 (1 hour)

**Why:** MSVC compiler, debugger, and IDE

**Installation:**

1. Download Visual Studio 2022 Community:
   ```
   https://visualstudio.microsoft.com/downloads/
   ```

2. Run installer, select these workloads:
   - ✅ **Desktop development with C++**
   - ✅ **C++ CMake tools for Windows**

3. Under "Individual Components", also select:
   - ✅ **C++ CMake tools for Windows**
   - ✅ **Git for Windows**
   - ✅ **C++ AddressSanitizer** (for debugging)

4. Install location: Default is fine

5. Verify installation:
   ```powershell
   # Open "Developer Command Prompt for VS 2022"
   cl
   # Should show: Microsoft (R) C/C++ Optimizing Compiler Version XX.XX.XXXXX
   ```

**Alternative: VS Code**
If you prefer VS Code:
```powershell
# Install VS Code
winget install Microsoft.VisualStudioCode

# Install C++ extension
code --install-extension ms-vscode.cpptools
code --install-extension ms-vscode.cmake-tools
```

---

### Step 2: CMake (15 minutes)

**Why:** Cross-platform build system

**Installation:**

Option A: Via Visual Studio Installer (recommended)
- Already installed with VS 2022 workload

Option B: Standalone installer
```
https://cmake.org/download/
Download: cmake-3.28.x-windows-x86_64.msi
```

**Verification:**
```powershell
cmake --version
# Should show: cmake version 3.20 or higher
```

**Add to PATH (if needed):**
```powershell
# Check if in PATH
where cmake

# If not found, add to PATH:
# Right-click "This PC" → Properties → Advanced → Environment Variables
# Edit "Path", add: C:\Program Files\CMake\bin
```

---

### Step 3: Git (15 minutes)

**Why:** Version control

**Installation:**

Option A: Via Visual Studio (already installed)

Option B: Standalone
```
https://git-scm.com/download/win
Download: Git-2.xx.x-64-bit.exe
```

**Configuration:**
```powershell
git --version
# Should show: git version 2.xx.x

# Configure Git
git config --global user.name "Your Name"
git config --global user.email "your.email@example.com"

# Verify
git config --list
```

---

### Step 4: PowerShell (Already Installed)

**Why:** Script execution for dependency downloads

**Verification:**
```powershell
$PSVersionTable.PSVersion
# Should show: Major version 5 or higher
```

**Enable Script Execution:**
```powershell
# Run PowerShell as Administrator
Set-ExecutionPolicy RemoteSigned -Scope CurrentUser

# Verify
Get-ExecutionPolicy
# Should show: RemoteSigned
```

---

## 📁 Project Setup

### Step 5: Create Project Directory (10 minutes)

**Directory Structure:**

```powershell
# Choose a location (example: C:\Projects)
New-Item -ItemType Directory -Path "C:\Projects\jester" -Force
Set-Location "C:\Projects\jester"

# Create main structure
$dirs = @(
    "src/core",
    "src/audio",
    "src/asr",
    "src/tts",
    "src/dcs",
    "src/conversation",
    "src/modes",
    "src/aircraft",
    "src/ui",
    "include/jester/core",
    "include/jester/audio",
    "include/jester/asr",
    "include/jester/tts",
    "include/jester/dcs",
    "include/jester/conversation",
    "include/jester/modes",
    "include/jester/aircraft",
    "include/jester/ui",
    "tests",
    "docs",
    "data/config",
    "data/patterns",
    "external",
    "logs",
    "scripts"
)

foreach ($dir in $dirs) {
    New-Item -ItemType Directory -Force -Path $dir | Out-Null
}

Write-Host "✓ Project structure created" -ForegroundColor Green
```

**Verify Structure:**
```powershell
tree /F /A > project_structure.txt
notepad project_structure.txt
```

Expected output:
```
JESTER
├── src/
│   ├── core/
│   ├── audio/
│   ├── asr/
│   ├── tts/
│   ├── dcs/
│   ├── conversation/
│   ├── modes/
│   ├── aircraft/
│   └── ui/
├── include/jester/
│   └── (mirrors src/)
├── tests/
├── docs/
├── data/
├── external/
└── scripts/
```

---

### Step 6: Initialize Git Repository (5 minutes)

```powershell
# Initialize repository
git init

# Create .gitignore
@"
# Build directories
build/
out/
bin/
lib/

# IDE files
.vs/
.vscode/
*.user
*.suo

# Compiled files
*.o
*.obj
*.exe
*.dll
*.pdb

# Logs
logs/
*.log

# Models (large files)
models/
external/onnxruntime/
*.onnx
*.onnx.json

# Temporary files
*.tmp
*~
"@ | Out-File -FilePath .gitignore -Encoding UTF8

# Initial commit
git add .gitignore
git commit -m "Initial commit - project structure"
```

---

## 📦 Understanding Current Codebase

### Step 7: Review Existing Components (30 minutes)

Based on your status report, you have these working components:

#### Core Application (`src/core/`)
```
application.h/cpp        - Main application lifecycle
config_manager.h/cpp     - Configuration system
log_manager.h/cpp        - Logging subsystem
event_bus.h/cpp          - Event publish/subscribe
```

**What they do:**
- **Application**: State machine, initialization, main loop
- **ConfigManager**: JSON config loading, thread-safe access
- **LogManager**: Multi-level logging to file/console
- **EventBus**: Decoupled component communication

#### Audio Subsystem (`src/audio/`)
```
audio_device_manager.h/cpp  - Device enumeration
audio_input.h/cpp           - Microphone capture
audio_output.h/cpp          - Speaker playback
audio_manager.h/cpp         - Coordinator
miniaudio_impl.cpp          - miniaudio integration
```

**What they do:**
- Enumerate audio devices
- Capture microphone input (16kHz)
- Play audio output (22050Hz)
- Thread-safe audio streaming

#### DCS Integration (`src/dcs/`)
```
dcs_connection.h            - Connection interface
mock_dcs_connection.h/cpp   - Test implementation
dcs_state.h/cpp             - Aircraft state
dcs_manager.h/cpp           - Connection manager
control_definitions.h/cpp   - Control mappings
```

**What they do:**
- Connect to DCS-BIOS (TCP socket)
- Parse aircraft state updates
- Send control commands
- Mock implementation for testing

#### Conversation System (`src/conversation/`)
```
intent.h/cpp                - Intent definitions
pattern_matcher.h/cpp       - Regex-based matching
intent_resolver.h/cpp       - Intent resolution
pattern_loader.h/cpp        - Load pattern files
conversation_manager.h/cpp  - Main coordinator
```

**What they do:**
- Define command intents
- Match text to intents using patterns
- Resolve ambiguous commands
- Manage conversation state

---

### Step 8: Verify Existing Build (30 minutes)

**Current Build Status:**
According to your status document, the code should build but voice components are broken/missing.

**Test the build:**

```powershell
# Clean start
Remove-Item -Recurse -Force build -ErrorAction SilentlyContinue

# Configure
cmake -B build -G "Visual Studio 17 2022" -A x64

# Build
cmake --build build --config Release

# Check for errors
# Note: May have warnings but should compile
```

**Expected Warnings:**
- Missing TTS implementation (we'll add JVE)
- Missing ASR implementation (we'll add JVE)
- Some TODOs in code

**What Should Build:**
- Core application
- Audio subsystem
- DCS integration (mock)
- Conversation framework
- Test executables

**Test Execution:**
```powershell
# Test audio subsystem
.\build\bin\Release\test_miniaudio.exe

# Expected output:
# - Lists audio devices
# - Shows device capabilities
# - May play test tone
```

---

## 🧪 Validation Checklist

Before moving to next document, verify:

### Tools Installed
- [ ] Visual Studio 2022 with C++ workload
- [ ] CMake 3.20+ accessible from command line
- [ ] Git configured with name and email
- [ ] PowerShell execution policy set
- [ ] All tools verified with version commands

### Project Structure
- [ ] Directory structure created
- [ ] .gitignore in place
- [ ] Git repository initialized
- [ ] Initial commit made

### Build System
- [ ] CMake configuration successful
- [ ] Project builds without fatal errors
- [ ] Warning messages understood
- [ ] Test executables generated

### Understanding
- [ ] Read status document (JVCE_STATUS_2-15-2026.md)
- [ ] Understand what's complete (Phase 0)
- [ ] Understand what's missing (TTS/ASR)
- [ ] Know why JVE is needed (Piper broken)

---

## 🐛 Troubleshooting

### Problem: CMake not found

**Solution:**
```powershell
# Check installation
where cmake

# If not found, reinstall via VS Installer
# Or download from cmake.org

# Add to PATH manually if needed
$env:PATH += ";C:\Program Files\CMake\bin"
```

### Problem: "Cannot run scripts" error

**Solution:**
```powershell
# Run as Administrator
Set-ExecutionPolicy RemoteSigned -Scope CurrentUser

# Verify
Get-ExecutionPolicy
```

### Problem: Build fails with "MSVC not found"

**Solution:**
```powershell
# Use Developer Command Prompt, not regular PowerShell
# Or run from VS 2022 → Tools → Command Line
```

### Problem: Git commands fail

**Solution:**
```powershell
# Configure Git
git config --global user.name "Your Name"
git config --global user.email "email@example.com"

# Test
git status
```

---

## 📝 Configuration File Review

### Understanding config.json

Located at: `data/config/config.json`

```json
{
  "audio": {
    "device": {
      "input": "default",
      "output": "default"
    },
    "sample_rate": {
      "input": 16000,
      "output": 22050
    }
  },
  "dcs": {
    "host": "localhost",
    "port": 5010,
    "auto_connect": true
  },
  "aircraft": {
    "current": "f4e"
  }
}
```

**What each section does:**
- **audio**: Audio device selection and sample rates
- **dcs**: DCS-BIOS connection settings
- **aircraft**: Current aircraft module

**Note:** More sections will be added as you implement features.

---

## 📚 Reference Material

### File Locations

**Configuration:**
- Config file: `data/config/config.json`
- Pattern files: `data/patterns/*.json`

**Logs:**
- Application log: `logs/jester.log`
- Rotates automatically when large

**Build Output:**
- Executables: `build/bin/Release/`
- Libraries: `build/lib/Release/`
- Test programs: `build/bin/Release/test_*.exe`

---

## 🎯 What You've Accomplished

✅ **Development Environment Ready**
- All tools installed and verified
- Project structure created
- Git repository initialized
- Existing code builds successfully

✅ **Foundation Understanding**
- Know what Phase 0 delivered
- Understand current architecture
- Identified what's missing (voice)
- Ready to implement JVE

---

## ⏭️ Next Steps

**You're now ready for Phase 1!**

Proceed to: **[02_JVE_Implementation_TTS.md](./02_JVE_Implementation_TTS.md)**

In the next document, you will:
1. Download JVE dependencies
2. Implement the phonemizer
3. Create the TTS engine
4. Test voice synthesis

**Estimated Time:** 6-8 hours (Day 1 of JVE implementation)

---

**Status:** ✅ Prerequisites Complete  
**Next:** [02_JVE_Implementation_TTS.md](./02_JVE_Implementation_TTS.md)
