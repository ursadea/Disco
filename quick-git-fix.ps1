# ========================================
# Quick Git History Fix
# Removes all .onnx files from history
# ========================================

$ErrorActionPreference = "Stop"

Write-Host ""
Write-Host "Quick Git History Cleanup" -ForegroundColor Cyan
Write-Host "Removing .onnx files from git history..." -ForegroundColor Yellow
Write-Host ""

# Remove .onnx files from index if still there
Write-Host "Step 1: Removing .onnx files from current index..." -ForegroundColor Cyan
git rm -rf --cached --ignore-unmatch *.onnx
git rm -rf --cached --ignore-unmatch voice_engine/models/
git rm -rf --cached --ignore-unmatch models/

# Commit the removal
Write-Host ""
Write-Host "Step 2: Committing .gitignore changes..." -ForegroundColor Cyan
git add .gitignore
git commit -m "fix: Remove .onnx model files and update .gitignore

- Add explicit ignores for voice_engine/models/ and models/ directories
- Remove all .onnx files from tracking
- Models should be downloaded via voice_engine scripts, not committed
- Fixes GitHub push rejection for files > 100MB"

Write-Host ""
Write-Host "Step 3: Removing from ALL history using filter-branch..." -ForegroundColor Cyan
Write-Host "(This may take a few minutes...)" -ForegroundColor Gray
Write-Host ""

# Remove from entire history
git filter-branch -f --index-filter `
    'git rm -rf --cached --ignore-unmatch "*.onnx" "voice_engine/models/" "models/"' `
    --prune-empty --tag-name-filter cat -- --all

Write-Host ""
Write-Host "Step 4: Cleanup..." -ForegroundColor Cyan

# Force cleanup
rm -rf .git/refs/original/ -ErrorAction SilentlyContinue
git reflog expire --expire=now --all
git gc --prune=now --aggressive

Write-Host ""
Write-Host "╔════════════════════════════════════════════╗" -ForegroundColor Green
Write-Host "║            Cleanup Complete!               ║" -ForegroundColor Green
Write-Host "╚════════════════════════════════════════════╝" -ForegroundColor Green
Write-Host ""
Write-Host "Ready to push!" -ForegroundColor Cyan
Write-Host ""
Write-Host "Run this command:" -ForegroundColor White
Write-Host "  git push origin master --force-with-lease" -ForegroundColor Green
Write-Host ""
