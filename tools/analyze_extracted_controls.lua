#!/usr/bin/env lua55
-- Analyze the extracted F-4E control data to understand structure and prepare for migration.

local json = require("dkjson")

local function analyze_controls(filepath)
    print("Analyzing controls from: " .. filepath)
    
    local file = io.open(filepath, "r")
    if not file then
        print("Error: Could not open file " .. filepath)
        return nil
    end
    
    local content = file:read("*all")
    file:close()
    
    local controls, pos, err = json.decode(content, 1, nil)
    if err then
        print("Error decoding JSON: " .. err)
        return nil
    end
    
    print("Total controls extracted: " .. #controls)
    
    -- Analyze by device
    local device_counts = {}
    local device_names = {}
    local class_counts = {}
    
    -- Check for missing fields
    local missing_device_id = {}
    local missing_command_on = {}
    local missing_arg = {}
    
    for i, control in ipairs(controls) do
        -- Count by device_id
        local device_id = control.device_id
        if device_id then
            device_counts[device_id] = (device_counts[device_id] or 0) + 1
            device_names[device_id] = control.device_name or "UNKNOWN"
        else
            table.insert(missing_device_id, i)
        end
        
        -- Check command_on
        if not control.command_on then
            table.insert(missing_command_on, i)
        end
        
        -- Check arg (for monitoring)
        if not control.arg then
            table.insert(missing_arg, i)
        end
        
        -- Count by class
        local class_field = control.class or "UNKNOWN"
        class_counts[class_field] = (class_counts[class_field] or 0) + 1
    end
    
    print("\n=== DEVICE BREAKDOWN ===")
    local sorted_devices = {}
    for device_id, _ in pairs(device_counts) do
        table.insert(sorted_devices, device_id)
    end
    table.sort(sorted_devices)
    
    for _, device_id in ipairs(sorted_devices) do
        print(string.format("Device %2d (%15s): %3d controls", 
            device_id, device_names[device_id], device_counts[device_id]))
    end
    
    print("\n=== CONTROL CLASS BREAKDOWN ===")
    local sorted_classes = {}
    for class_type, _ in pairs(class_counts) do
        table.insert(sorted_classes, class_type)
    end
    table.sort(sorted_classes)
    
    for _, class_type in ipairs(sorted_classes) do
        print(string.format("%-8s: %3d controls", class_type, class_counts[class_type]))
    end
    
    print("\n=== FIELD VALIDATION ===")
    print("Missing device_id: " .. #missing_device_id .. " controls")
    print("Missing command_on: " .. #missing_command_on .. " controls")
    print("Missing arg: " .. #missing_arg .. " controls")
    
    -- Show sample controls
    print("\n=== SAMPLE CONTROLS (first 5) ===")
    for i = 1, math.min(5, #controls) do
        local c = controls[i]
        print(string.format("%2d. %-30s | dev:%2d | cmd_on:%4d | arg:%4d | class:%-4s | hint:%s",
            i, c.name or "NO_NAME", c.device_id or 0, c.command_on or 0, c.arg or 0, 
            c.class or "??", c.hint or "NO_HINT"))
    end
    
    -- Look for RWR-related controls
    print("\n=== RWR-RELATED CONTROLS ===")
    local rwr_controls = {}
    for _, control in ipairs(controls) do
        local name = (control.name or ""):upper()
        local hint = (control.hint or ""):upper()
        if name:find("RWR") or hint:find("RWR") or name:find("LAUNCH") or hint:find("LAUNCH") then
            table.insert(rwr_controls, control)
        end
    end
    
    if #rwr_controls > 0 then
        print("Found " .. #rwr_controls .. " RWR-related controls:")
        for i = 1, math.min(10, #rwr_controls) do
            local c = rwr_controls[i]
            print(string.format("  %-30s | dev:%2d | cmd_on:%4d | arg:%4d | hint:%s",
                c.name or "NO_NAME", c.device_id or 0, c.command_on or 0, c.arg or 0, c.hint or "NO_HINT"))
        end
    else
        print("No RWR-related controls found")
    end
    
    return controls
end

-- Main execution
local controls = analyze_controls("docs/Docs 3-28-2026/f-4e_disco_controls.json")

-- Save analysis for reference (simplified)
if controls then
    local analysis = {
        total_controls = #controls,
        -- Note: We're not saving the full breakdown to keep it simple
    }
    
    local file = io.open("tools/control_analysis.json", "w")
    if file then
        file:write(json.encode(analysis, { indent = true }))
        file:close()
        print("\nAnalysis saved to: tools/control_analysis.json")
    end
end