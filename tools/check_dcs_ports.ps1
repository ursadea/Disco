# Disco Flight Assistant - DCS Port Conflict Diagnostic Script
# This script checks for potential port conflicts between Disco and DCS-BIOS

Write-Host "=========================================" -ForegroundColor Cyan
Write-Host "Disco Flight Assistant - Port Diagnostic" -ForegroundColor Cyan
Write-Host "=========================================" -ForegroundColor Cyan
Write-Host ""

# Define default ports
$discoExportPort = 7779  # DCS -> Disco
$discoCommandPort = 7780  # Disco -> DCS
$dcsBiosExportPort = 5010  # DCS-BIOS multicast
$dcsBiosCommandPort = 7778  # DCS-BIOS commands

# Check if config.json exists and read ports
$configPath = Join-Path $PSScriptRoot "..\data\config\config.json"
if (Test-Path $configPath) {
    Write-Host "Reading configuration from: $configPath" -ForegroundColor Yellow
    try {
        $config = Get-Content $configPath -Raw | ConvertFrom-Json
        if ($config.dcs.export_port) {
            $discoExportPort = $config.dcs.export_port
        }
        if ($config.dcs.command_port) {
            $discoCommandPort = $config.dcs.command_port
        }
        Write-Host "Configured Disco ports:" -ForegroundColor Green
        Write-Host "  Export Port (DCS->Disco): $discoExportPort" -ForegroundColor Green
        Write-Host "  Command Port (Disco->DCS): $discoCommandPort" -ForegroundColor Green
    } catch {
        Write-Host "Warning: Could not parse config.json, using default ports" -ForegroundColor Yellow
    }
} else {
    Write-Host "Warning: config.json not found, using default ports" -ForegroundColor Yellow
}

Write-Host ""

# Function to check if a port is in use
function Test-PortInUse {
    param([int]$Port)
    
    try {
        $listener = New-Object System.Net.Sockets.TcpListener([System.Net.IPAddress]::Any, $Port)
        $listener.Start()
        $listener.Stop()
        return $false
    } catch {
        return $true
    }
}

# Check Disco ports
Write-Host "Checking Disco ports:" -ForegroundColor Cyan
$discoExportInUse = Test-PortInUse -Port $discoExportPort
$discoCommandInUse = Test-PortInUse -Port $discoCommandPort

if ($discoExportInUse) {
    Write-Host "  [!] Export port $discoExportPort is in use" -ForegroundColor Red
} else {
    Write-Host "  [OK] Export port $discoExportPort is available" -ForegroundColor Green
}

if ($discoCommandInUse) {
    Write-Host "  [!] Command port $discoCommandPort is in use" -ForegroundColor Red
} else {
    Write-Host "  [OK] Command port $discoCommandPort is available" -ForegroundColor Green
}

Write-Host ""

# Check for DCS-BIOS conflicts
Write-Host "Checking for DCS-BIOS conflicts:" -ForegroundColor Cyan
$conflictFound = $false

if ($discoExportPort -eq $dcsBiosExportPort -or $discoExportPort -eq $dcsBiosCommandPort) {
    Write-Host "  [!] Export port $discoExportPort conflicts with DCS-BIOS ports (5010/7778)" -ForegroundColor Red
    $conflictFound = $true
}

if ($discoCommandPort -eq $dcsBiosExportPort -or $discoCommandPort -eq $dcsBiosCommandPort) {
    Write-Host "  [!] Command port $discoCommandPort conflicts with DCS-BIOS ports (5010/7778)" -ForegroundColor Red
    $conflictFound = $true
}

if (-not $conflictFound) {
    Write-Host "  [OK] No conflicts with DCS-BIOS default ports" -ForegroundColor Green
}

Write-Host ""

# Check common DCS processes
Write-Host "Checking for running DCS processes:" -ForegroundColor Cyan
$dcsProcesses = @("DCS", "DCS_updater", "DCS-SRS", "DCS-BIOS")
foreach ($process in $dcsProcesses) {
    $running = Get-Process -Name $process -ErrorAction SilentlyContinue
    if ($running) {
        Write-Host "  [OK] $process is running" -ForegroundColor Green
    } else {
        Write-Host "  [ ] $process is not running" -ForegroundColor Gray
    }
}

Write-Host ""

# Check firewall rules
Write-Host "Checking Windows Firewall rules:" -ForegroundColor Cyan
$firewallRules = Get-NetFirewallRule -DisplayName "*Disco*" -ErrorAction SilentlyContinue
if ($firewallRules) {
    foreach ($rule in $firewallRules) {
        Write-Host "  [OK] Found rule: $($rule.DisplayName)" -ForegroundColor Green
    }
} else {
    Write-Host "  [!] No firewall rules found for Disco" -ForegroundColor Yellow
    Write-Host "      Consider adding rules for ports $discoExportPort and $discoCommandPort" -ForegroundColor Yellow
}

Write-Host ""

# Summary
Write-Host "=========================================" -ForegroundColor Cyan
Write-Host "Summary:" -ForegroundColor Cyan
Write-Host "=========================================" -ForegroundColor Cyan

if ($discoExportInUse -or $discoCommandInUse) {
    Write-Host "[!] Port conflict detected. Disco may not connect to DCS." -ForegroundColor Red
    Write-Host "    Solution: Close other applications using these ports or change Disco ports." -ForegroundColor Yellow
} elseif ($conflictFound) {
    Write-Host "[!] DCS-BIOS port conflict detected." -ForegroundColor Red
    Write-Host "    Solution: Change Disco ports in config.json or disable DCS-BIOS." -ForegroundColor Yellow
} else {
    Write-Host "[OK] All ports are available. No conflicts detected." -ForegroundColor Green
}

Write-Host ""
