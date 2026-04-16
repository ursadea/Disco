# =============================================================================
# Migrate-Actions.ps1
#
# Reads data/F4E_CommandTable.json (old named-action schema) and
# disco-io/data/F-4E.json (new input/output schema), matches each action step
# by (device_id, command_id), then injects an "actions" array into F-4E.json.
#
# Usage:
#   pwsh -File tools\Migrate-Actions.ps1
#
# After running, F-4E.json will contain a new top-level "actions" array.
# Re-running is idempotent -- existing "actions" key is replaced.
# =============================================================================

$ErrorActionPreference = "Stop"

$repoRoot      = Split-Path $PSScriptRoot -Parent
$oldJsonPath   = Join-Path $repoRoot "data\F4E_CommandTable.json"
$newJsonPath   = Join-Path $repoRoot "disco-io\data\F-4E.json"

if (-not (Test-Path $oldJsonPath)) { Write-Error "Not found: $oldJsonPath"; exit 1 }
if (-not (Test-Path $newJsonPath)) { Write-Error "Not found: $newJsonPath"; exit 1 }

$old = Get-Content $oldJsonPath -Raw | ConvertFrom-Json
$new = Get-Content $newJsonPath -Raw | ConvertFrom-Json

# Build a lookup: (device_id, command_id) -> list of InputDef objects
# (multiple inputs can share the same device+command on different axes)
$inputsByKey = @{}
foreach ($inp in $new.inputs) {
    if ($null -eq $inp.device_id -or $null -eq $inp.command_id) { continue }
    $key = "$($inp.device_id):$($inp.command_id)"
    if (-not $inputsByKey.ContainsKey($key)) {
        $inputsByKey[$key] = [System.Collections.Generic.List[object]]::new()
    }
    $inputsByKey[$key].Add($inp)
}

# Infer a category from an action id (e.g. "GEAR_DOWN" -> "Gear & Hook")
function InferCategory($actionId) {
    if ($actionId -match '^GEAR_|^HOOK_|^ANTISKID_')          { return "Gear & Hook" }
    if ($actionId -match '^SPEED_BRAKE_')                      { return "Control Surfaces" }
    if ($actionId -match '^FLAPS_')                            { return "Control Surfaces" }
    if ($actionId -match '^MASTER_ARM_')                       { return "Weapons" }
    if ($actionId -match '^RWR_' -and $actionId -notmatch '^WSO_') { return "PLT RWR" }
    if ($actionId -match '^WSO_RWR_')                          { return "WSO RWR" }
    if ($actionId -match '^NAV_LIGHTS_|^LANDING_LIGHT_|^POSITION_LIGHTS_|^TAXI_LIGHT_') { return "Exterior Lights" }
    if ($actionId -match '^CANOPY_')                           { return "Canopy" }
    if ($actionId -match '^ENGINE_')                           { return "Engine Controls" }
    if ($actionId -match '^AUTOPILOT_|^ALT_HOLD_')             { return "Autopilot" }
    if ($actionId -match '^STAB_AUG_')                         { return "Stability Augmentation" }
    if ($actionId -match '^MASTER_CAUTION_')                   { return "Warnings" }
    if ($actionId -match '^RADAR_')                            { return "Radar" }
    if ($actionId -match '^PITOT_')                            { return "Pitot Static" }
    if ($actionId -match '^COUNTERMEASURE_')                   { return "Countermeasures" }
    return "Misc"
}

# Process each action from the old schema
$actions        = [System.Collections.Generic.List[object]]::new()
$unmatched      = [System.Collections.Generic.List[string]]::new()
$ambiguous      = [System.Collections.Generic.List[string]]::new()

# old.actions is a PSCustomObject; iterate its properties
$actionNames = $old.actions.PSObject.Properties |
    Where-Object { $_.Name -notlike '_*' } |
    ForEach-Object { $_.Name }

foreach ($actionName in $actionNames) {
    $clicks = $old.actions.$actionName
    if ($clicks -isnot [array] -and $clicks -isnot [System.Collections.IEnumerable]) { continue }

    $steps   = [System.Collections.Generic.List[object]]::new()
    $allDesc = @()
    $ok      = $true

    foreach ($click in $clicks) {
        $key     = "$($click.deviceId):$($click.cmdId)"
        $matches = $inputsByKey[$key]

        if (-not $matches -or $matches.Count -eq 0) {
            $unmatched.Add("$actionName step dev=$($click.deviceId) cmd=$($click.cmdId) val=$($click.value) — no matching input found")
            $ok = $false
            # Still emit an unresolved step so the JSON is complete (with a note)
            $steps.Add([PSCustomObject]@{
                input_id = "UNRESOLVED_dev$($click.deviceId)_cmd$($click.cmdId)"
                value    = [double]$click.value
            })
        } elseif ($matches.Count -eq 1) {
            $steps.Add([PSCustomObject]@{
                input_id = $matches[0].id
                value    = [double]$click.value
            })
        } else {
            # Multiple inputs share this device+command; pick the one whose
            # description/category best matches the action name (heuristic).
            # Fall back to first match and log ambiguity.
            $best = $matches[0]
            $ambiguous.Add("$actionName dev=$($click.deviceId) cmd=$($click.cmdId): $($matches.Count) candidates ($( ($matches | ForEach-Object { $_.id }) -join ', ')) — used $($best.id)")
            $steps.Add([PSCustomObject]@{
                input_id = $best.id
                value    = [double]$click.value
            })
        }

        $allDesc += $click.description
    }

    $description = if ($allDesc.Count -eq 1) { $allDesc[0] } else { $allDesc -join "; " }

    $actions.Add([PSCustomObject]@{
        id          = $actionName
        description = $description
        category    = InferCategory $actionName
        steps       = $steps.ToArray()
    })
}

# Report
Write-Host ""
Write-Host "Actions migrated : $($actions.Count)" -ForegroundColor Cyan
if ($unmatched.Count -gt 0) {
    Write-Host "UNRESOLVED steps : $($unmatched.Count)" -ForegroundColor Red
    $unmatched | ForEach-Object { Write-Host "  [UNRESOLVED] $_" -ForegroundColor Red }
} else {
    Write-Host "Unresolved steps : 0" -ForegroundColor Green
}
if ($ambiguous.Count -gt 0) {
    Write-Host "Ambiguous (multi-match) : $($ambiguous.Count)" -ForegroundColor Yellow
    $ambiguous | ForEach-Object { Write-Host "  [AMBIGUOUS]  $_" -ForegroundColor Yellow }
}
Write-Host ""

# Inject "actions" into F-4E.json
# We use raw text manipulation to preserve the formatting of the existing JSON.
# Strategy: read as text, find the closing "}" of the root object, insert before it.

$rawJson    = Get-Content $newJsonPath -Raw
$actionsObj = $actions.ToArray()

# Serialize the actions array with indentation
$actionsJson = $actionsObj | ConvertTo-Json -Depth 10

# We need to insert  ,\n  "actions": <array>\n  before the final closing }
# Find last } in file
$insertPos = $rawJson.LastIndexOf('}')
if ($insertPos -lt 0) { Write-Error "Cannot find closing } in F-4E.json"; exit 1 }

# Remove existing "actions" key if present (idempotent re-run)
$rawJson = $rawJson -replace ',\s*"actions"\s*:\s*\[[\s\S]*?\](\s*)\}(\s*)$', '}$2'

$insertPos = $rawJson.LastIndexOf('}')

$before = $rawJson.Substring(0, $insertPos).TrimEnd()
$after  = $rawJson.Substring($insertPos)

$newContent = $before + ",`n  `"actions`": " + $actionsJson + "`n" + $after

Set-Content -Path $newJsonPath -Value $newContent -Encoding UTF8 -NoNewline

$lineCount = ($newContent -split "`n").Count
Write-Host "Updated: $newJsonPath  (~$lineCount lines)" -ForegroundColor Green
