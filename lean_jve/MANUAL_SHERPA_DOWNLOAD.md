# Manual Sherpa-ONNX Download Instructions

Due to GitHub rate limiting or version naming changes, please download manually:

## Step 1: Download Sherpa-ONNX Prebuilt

1. **Go to**: https://github.com/k2-fsa/sherpa-onnx/releases
2. **Find the latest release** (usually at the top)
3. **Look for**: `sherpa-onnx-v{version}-win-x64.zip` or `sherpa-onnx-v{version}-win-x64.tar.bz2`
4. **Download it** to `lean_jve/external/`

## Step 2: Extract to Correct Location

```powershell
# From lean_jve directory
# If you downloaded .zip:
Expand-Archive external/sherpa-onnx-v*-win-x64.zip -DestinationPath external/
mv external/sherpa-onnx-v*-win-x64 external/sherpa-onnx

# If you downloaded .tar.bz2, use 7-Zip or WSL:
# 7-Zip method:
# & "C:\Program Files\7-Zip\7z.exe" x external/sherpa-onnx-*.tar.bz2 -o"external/"
# & "C:\Program Files\7-Zip\7z.exe" x external/sherpa-onnx-*.tar -o"external/"

# WSL method:
# wsl tar xf external/sherpa-onnx-*.tar.bz2 -C external/
```

## Step 3: Verify Structure

After extraction, you should have:
```
lean_jve/external/sherpa-onnx/
├── lib/
│   ├── sherpa-onnx-c-api.dll        ← Main DLL
│   ├── sherpa-onnx-c-api.lib        ← Link library
│   └── (other DLLs)                 ← Runtime dependencies
└── include/
    └── sherpa-onnx/
        └── c-api/
            └── c-api.h              ← Headers
```

## Step 4: Run Verification

```powershell
# Check if files exist:
Test-Path external/sherpa-onnx/lib/sherpa-onnx-c-api.dll
Test-Path external/sherpa-onnx/lib/sherpa-onnx-c-api.lib
Test-Path external/sherpa-onnx/include/sherpa-onnx/c-api/c-api.h
```

All should return `True`.

## Alternative: Quick Manual Check

Run this PowerShell command to see what's actually available:
```powershell
# Check current GitHub releases API
Invoke-RestMethod -Uri "https://api.github.com/repos/k2-fsa/sherpa-onnx/releases/latest" | 
Select-Object -ExpandProperty assets | 
Where-Object { $_.name -like "*win-x64*" } | 
Select-Object name, browser_download_url
```