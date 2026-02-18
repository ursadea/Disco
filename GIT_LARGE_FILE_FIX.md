# Git Large File Problem - RESOLVED ✅

## Problem
GitHub rejected push because .onnx model files exceeded 100MB limit:
- `encoder-epoch-99-avg-1.onnx` (337.28 MB) ❌
- `encoder-epoch-99-avg-1.int8.onnx` (179.09 MB) ❌
- `en_US-joe-medium.onnx` (60.22 MB) ⚠️
- `en_US-lessac-medium.onnx` (60.27 MB) ⚠️

## Root Cause
Model files were committed before .gitignore was properly configured. Even after adding to .gitignore and running `git rm --cached`, they remained in git history.

## Solution Applied

### 1. Updated .gitignore
Added explicit ignores for all model directories:
```gitignore
# Model files - downloaded by lean_jve scripts
*.onnx
*.onnx.json
lean_jve/models/
models/asr/
models/tts/
```

### 2. Removed from Git History
Used `git filter-branch` to remove all .onnx files from entire git history:
```powershell
git filter-branch -f --index-filter `
    'git rm -rf --cached --ignore-unmatch "*.onnx" "lean_jve/models/" "models/"' `
    --prune-empty --tag-name-filter cat -- --all
```

### 3. Cleaned Up Repository
```powershell
Remove-Item .git/refs/original -Recurse -Force
git reflog expire --expire=now --all
git gc --prune=now --aggressive
```

### 4. Force Pushed
```powershell
git push origin master --force-with-lease
```

## Results

✅ **Push Successful**
- All large files removed from history
- Repository size reduced significantly
- GitHub accepted the push
- No more size warnings or errors

## What Models Are Affected

These model files should **NEVER** be committed:

### TTS Models (lean_jve/models/tts/)
- ❌ `*.onnx` files (60-70 MB each)
- ❌ `espeak-ng-data/` directory (configuration files)
- ✅ Downloaded via `lean_jve/scripts/01_download_model.ps1`

### ASR Models (lean_jve/models/asr/)
- ❌ `*.onnx` files (180-340 MB each)
- ❌ Zipformer model directory
- ❌ VAD model files
- ✅ Downloaded via:
  - `lean_jve/scripts/02_download_vad.ps1`
  - `lean_jve/scripts/03_download_zipformer.ps1`

## How to Set Up Models

**For new clones:**
```powershell
cd lean_jve

# Download Sherpa-ONNX runtime
.\scripts\00_download_sherpa.ps1

# Download TTS model
.\scripts\01_download_model.ps1

# Download ASR models
.\scripts\02_download_vad.ps1
.\scripts\03_download_zipformer.ps1
```

## Prevention

The updated `.gitignore` now prevents these files from being accidentally committed:

1. **Pattern-based ignores**: `*.onnx`, `*.onnx.json`
2. **Directory ignores**: `lean_jve/models/`, `models/`
3. **Clear comments**: Explains why these are ignored

## Scripts Created

### quick-git-fix.ps1
Automated script that:
- Removes .onnx files from current index
- Removes .onnx files from entire git history
- Cleans up git database
- Prepares for force push

**Usage:**
```powershell
.\quick-git-fix.ps1
git push origin master --force-with-lease
```

### fix-git-history.ps1
More detailed version with:
- Safety checks
- Large file detection
- Step-by-step verification
- Comprehensive error handling

## Important Notes

### For Collaborators
If anyone else has cloned the repository, they need to:

```powershell
# Fetch the rewritten history
git fetch origin

# Reset to match remote (WARNING: loses local changes)
git reset --hard origin/master

# Re-download models
cd lean_jve
.\scripts\00_download_sherpa.ps1
.\scripts\01_download_model.ps1
.\scripts\02_download_vad.ps1
.\scripts\03_download_zipformer.ps1
```

### Why Force Push Was Necessary
- History rewriting (`git filter-branch`) changes commit hashes
- Normal push rejected because histories diverged
- `--force-with-lease` safely overwrites remote history
- Used instead of `--force` to prevent accidental overwrites

### Size Comparison
**Before:**
- Repository with large files: ~630 MB
- GitHub rejection: Files > 100MB

**After:**
- Repository without models: ~10-20 MB
- Clean git history
- Models downloaded on demand

## Verification

Check that models are ignored:
```powershell
# Should show no .onnx files
git status

# Should show models in ignore list
git check-ignore lean_jve/models/tts/*.onnx
# Output: lean_jve/models/tts/*.onnx (if properly ignored)
```

## Lessons Learned

1. ✅ **Always configure .gitignore first** before committing large files
2. ✅ **Use download scripts** for large binary dependencies
3. ✅ **Document model download process** in README/setup scripts
4. ✅ **Test .gitignore** before first commit
5. ✅ **Consider Git LFS** for truly necessary large files (not needed here)

## Status: RESOLVED ✅

- [x] Large files removed from git history
- [x] .gitignore properly configured
- [x] Push to GitHub successful
- [x] Models downloadable via scripts
- [x] Documentation updated
- [x] Build system unaffected

**The repository is now clean and ready for collaborative development!**
