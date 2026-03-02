# Disco DCS Scripts — Deployment Guide

## What Goes Where

| File in this repo | Deploy to |
|---|---|
| `Disco/DiscoExport.lua` | `%USERPROFILE%\Saved Games\DCS\Scripts\Disco\DiscoExport.lua` |
| `Disco/DiscoArguments.lua` | `%USERPROFILE%\Saved Games\DCS\Scripts\Disco\DiscoArguments.lua` |
| `Export_lua_snippet.lua` | **Paste contents** into `%USERPROFILE%\Saved Games\DCS\Scripts\Export.lua` |

## Quick Install

```powershell
# Run from the Disco repo root
$dcsScripts = "$env:USERPROFILE\Saved Games\DCS\Scripts"
New-Item -ItemType Directory -Force "$dcsScripts\Disco" | Out-Null
Copy-Item "dcs_scripts\Disco\DiscoExport.lua"    "$dcsScripts\Disco\"
Copy-Item "dcs_scripts\Disco\DiscoArguments.lua" "$dcsScripts\Disco\"
```

Then **manually append** the contents of `Export_lua_snippet.lua` to  
`%USERPROFILE%\Saved Games\DCS\Scripts\Export.lua`.

## Ports Used

| Direction | Port | Protocol | Purpose |
|---|---|---|---|
| DCS → Disco.exe | **7779** | UDP unicast | JSON telemetry (20 Hz) |
| Disco.exe → DCS | **7780** | UDP unicast | `CLICK` commands |

These ports do **not** conflict with DCS-BIOS (ports 5010 / 7778).

## Verifying Installation

1. Launch DCS with any F-4E mission.
2. Check `%USERPROFILE%\Saved Games\DCS\Logs\dcs.log` for:
   ```
   DISCO INFO Disco Export Plugin v1.0 started.
   DISCO INFO OUT -> 127.0.0.1:7779  IN <- port 7780
   ```
3. Use a UDP listener to confirm packets on port 7779:
   ```powershell
   # PowerShell UDP listener (run while DCS is active)
   $udp = New-Object System.Net.Sockets.UdpClient 7779
   $ep  = New-Object System.Net.IPEndPoint ([System.Net.IPAddress]::Any, 0)
   while ($true) { $bytes = $udp.Receive([ref]$ep); [Text.Encoding]::UTF8.GetString($bytes) }
   ```
4. You should see JSON packets like:
   ```json
   {"t":1234.567,"ac":"F-4E","ias":150.00,"tas":165.00,...}
   ```

## Filling In Argument Numbers (Witchcraft Discovery)

The `DiscoArguments.lua` file ships with **placeholder values** (`???` commented
out). Before cockpit argument monitoring works, you must discover the real
argument numbers using the DCS Witchcraft Lua console or the built-in
`DEBUG_DUMP` command.

### Using DEBUG_DUMP

1. With DCS and Disco running, send `DEBUG_DUMP` to port 7780:
   ```powershell
   $udp = New-Object System.Net.Sockets.UdpClient
   $udp.Connect("127.0.0.1", 7780)
   $bytes = [Text.Encoding]::ASCII.GetBytes("DEBUG_DUMP`n")
   $udp.Send($bytes, $bytes.Length)
   ```
2. Open `dcs.log` and search for `DISCO`. You will find a section listing
   every non-zero argument value on `GetDevice(0)`.
3. Trigger a cockpit change (lower gear, press a button).
4. Send `DEBUG_DUMP` again and compare the two log sections.
5. The argument number that changed is the one you need.
6. Edit `DiscoArguments.lua` with the real number, then send `ARGS_RELOAD`:
   ```powershell
   $bytes = [Text.Encoding]::ASCII.GetBytes("ARGS_RELOAD`n")
   $udp.Send($bytes, $bytes.Length)
   ```

### Using Witchcraft Console (faster for multiple args)

```lua
-- Paste into Witchcraft console while in the cockpit:
for i = 0, 999 do
  local v = GetDevice(0):get_argument_value(i)
  if v and math.abs(v) > 0.001 then
    log.write("DISCO_ARG", log.INFO, "arg["..i.."] = "..string.format("%.4f",v))
  end
end
```

Run before and after each switch operation to isolate the arg number.

## Coexistence with DCS-BIOS

Disco and DCS-BIOS can coexist in `Export.lua`. Keep your existing DCS-BIOS
`dofile()` line and add the Disco snippet alongside it. Disco uses different
ports (7779/7780) and does not interfere with DCS-BIOS (5010/7778).

```lua
-- Example Export.lua with both:
dofile(lfs.writedir().."Scripts/DCS-BIOS/BIOS.lua")   -- DCS-BIOS (if used)

local discoOk, discoErr = pcall(function()            -- Disco
    local lfs = require("lfs")
    dofile(lfs.writedir() .. "Scripts\\Disco\\DiscoExport.lua")
end)
if not discoOk then
    log.write("DISCO", log.ERROR, "DiscoExport.lua failed: " .. tostring(discoErr))
end
```
