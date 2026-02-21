# ========================================
# Git History Cleanup Script
# Removes large .onnx model files from git history
# ========================================
# WARNING: This rewrites git history. Make a backup first!

$ErrorActionPreference = "Stop"

Write-Host ""
Write-Host "╔════════════════════════════════════════════╗" -ForegroundColor Yellow
Write-Host "║   Git History Cleanup - Large Files       ║" -ForegroundColor Yellow
Write-Host "╚════════════════════════════════════════════╝" -ForegroundColor Yellow
Write-Host ""
Write-Host "This script will remove large .onnx files from git history." -ForegroundColor Yellow
Write-Host "This is necessary because GitHub rejects files > 100MB." -ForegroundColor Yellow
Write-Host ""
Write-Host "WARNING: This REWRITES git history!" -ForegroundColor Red
Write-Host ""

# Check if git repo
if (-not (Test-Path .git)) {
    Write-Host "ERROR: Not in a git repository" -ForegroundColor Red
    exit 1
}

# Backup current branch
$currentBranch = git branch --show-current
Write-Host "Current branch: $currentBranch" -ForegroundColor Cyan
Write-Host ""

# Check for uncommitted changes
$status = git status --porcelain
if ($status) {
    Write-Host "ERROR: You have uncommitted changes." -ForegroundColor Red
    Write-Host "Please commit or stash them first." -ForegroundColor Yellow
    Write-Host ""
    git status
    exit 1
}

Write-Host "Step 1: Removing .onnx files from git history..." -ForegroundColor Cyan
Write-Host ""

# Method 1: Use git filter-branch (built-in, slower but reliable)
Write-Host "Using git filter-branch to remove model files..." -ForegroundColor Gray

# Files to remove
$filesToRemove = @(
    "voice_engine/models/tts/en_US-lessac-medium.onnx",
    "voice_engine/models/tts/vits-piper-en_US-joe-medium/en_US-joe-medium.onnx",
    "voice_engine/models/asr/sherpa-onnx-zipformer-en-2023-04-01/encoder-epoch-99-avg-1.int8.onnx",
    "voice_engine/models/asr/sherpa-onnx-zipformer-en-2023-04-01/encoder-epoch-99-avg-1.onnx"
)

# Build the filter-branch command
# Remove all .onnx files from history
Write-Host "Removing all .onnx files from entire git history..." -ForegroundColor Yellow
Write-Host "(This may take a few minutes...)" -ForegroundColor Gray
Write-Host ""

git filter-branch --force --index-filter `
    "git rm -rf --cached --ignore-unmatch '*.onnx' 'voice_engine/models/' 'models/'" `
    --prune-empty --tag-name-filter cat -- --all

if ($LASTEXITCODE -ne 0) {
    Write-Host ""
    Write-Host "ERROR: git filter-branch failed" -ForegroundColor Red
    exit 1
}

Write-Host ""
Write-Host "Step 2: Cleaning up refs..." -ForegroundColor Cyan

# Remove backup refs created by filter-branch
git for-each-ref --format="%(refname)" refs/original/ | ForEach-Object {
    git update-ref -d $_
}

# Expire reflog
Write-Host "Expiring reflog..." -ForegroundColor Gray
git reflog expire --expire=now --all

# Garbage collect
Write-Host "Running garbage collection..." -ForegroundColor Gray
git gc --prune=now --aggressive

Write-Host ""
Write-Host "Step 3: Verifying cleanup..." -ForegroundColor Cyan
Write-Host ""

# Check repo size
$repoSize = (Get-ChildItem .git -Recurse | Measure-Object -Property Length -Sum).Sum / 1MB
Write-Host "Repository size: $([math]::Round($repoSize, 2)) MB" -ForegroundColor White

# Check for remaining large files
Write-Host ""
Write-Host "Checking for large files (>10MB) in history..." -ForegroundColor Gray
$largeFiles = git rev-list --objects --all | 
    git cat-file --batch-check='%(objecttype) %(objectname) %(objectsize) %(rest)' |
    Where-Object { $_ -match '^blob' } |
    Where-Object { [int]($_ -split ' ')[2] -gt 10485760 } |
    ForEach-Object {
        $parts = $_ -split ' '
        [PSCustomObject]@{
            Size = [math]::Round([int]$parts[2] / 1MB, 2)
            File = $parts[3]
        }
    } |
    Sort-Object Size -Descending

if ($largeFiles) {
    Write-Host ""
    Write-Host "WARNING: Still found large files:" -ForegroundColor Yellow
    $largeFiles | ForEach-Object {
        Write-Host "  $($_.Size) MB - $($_.File)" -ForegroundColor Yellow
    }
    Write-Host ""
    Write-Host "You may want to run this script again or use BFG Repo-Cleaner." -ForegroundColor Yellow
} else {
    Write-Host "✓ No large files found in history" -ForegroundColor Green
}

Write-Host ""
Write-Host "╔════════════════════════════════════════════╗" -ForegroundColor Green
Write-Host "║       Cleanup Complete                     ║" -ForegroundColor Green
Write-Host "╚════════════════════════════════════════════╝" -ForegroundColor Green
Write-Host ""
Write-Host "Next steps:" -ForegroundColor Cyan
Write-Host ""
Write-Host "1. Verify the changes:" -ForegroundColor White
Write-Host "   git log --oneline --graph --all" -ForegroundColor Gray
Write-Host ""
Write-Host "2. Force push to remote (CAUTION: rewrites remote history):" -ForegroundColor White
Write-Host "   git push origin master --force" -ForegroundColor Gray
Write-Host ""
Write-Host "   OR if working with others:" -ForegroundColor White
Write-Host "   git push origin master --force-with-lease" -ForegroundColor Gray
Write-Host ""
Write-Host "IMPORTANT: All collaborators will need to re-clone or reset:" -ForegroundColor Yellow
Write-Host "   git fetch origin" -ForegroundColor Gray
Write-Host "   git reset --hard origin/master" -ForegroundColor Gray
Write-Host ""
