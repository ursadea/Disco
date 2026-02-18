Write-Host "Creating eSpeak-ng import library..." -ForegroundColor Cyan

$EspeakDir = "lean_jve/external/espeak-ng"
$DllPath = "$EspeakDir/libespeak-ng.dll"
$DefPath = "$EspeakDir/libespeak-ng.def"
$LibPath = "$EspeakDir/libespeak-ng.lib"

if (!(Test-Path $DllPath)) {
    Write-Host "DLL not found at $DllPath" -ForegroundColor Red
    exit 1
}

Write-Host "Creating .def file..." -ForegroundColor Yellow

$defContent = @"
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
    espeak_ng_InitializeOutput
    espeak_ng_STATUS_TO_C_API
"@

$defContent | Out-File -FilePath $DefPath -Encoding ASCII
Write-Host "  def file created" -ForegroundColor Green

Write-Host "Finding Visual Studio lib.exe..." -ForegroundColor Yellow

$VsWhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"

if (!(Test-Path $VsWhere)) {
    Write-Host "vswhere.exe not found" -ForegroundColor Red
    exit 1
}

$VsPath = & $VsWhere -latest -property installationPath
if (!$VsPath) {
    Write-Host "Visual Studio not found" -ForegroundColor Red
    exit 1
}

$LibExe = Get-ChildItem -Path "$VsPath\VC\Tools\MSVC" -Filter "lib.exe" -Recurse -ErrorAction SilentlyContinue | Where-Object { $_.FullName -match "x64" } | Select-Object -First 1

if (!$LibExe) {
    Write-Host "lib.exe not found" -ForegroundColor Red
    exit 1
}

Write-Host "  Found: $($LibExe.FullName)" -ForegroundColor Green

Write-Host "Creating .lib file..." -ForegroundColor Yellow

Push-Location $EspeakDir
& $LibExe.FullName /def:libespeak-ng.def /out:libespeak-ng.lib /machine:x64 2>&1 | Out-Null
Pop-Location

if (Test-Path $LibPath) {
    Write-Host "  Import library created" -ForegroundColor Green
    Write-Host ""
    Write-Host "eSpeak-ng import library ready!" -ForegroundColor Green
}
else {
    Write-Host "  Failed to create .lib file" -ForegroundColor Red
    exit 1
}
