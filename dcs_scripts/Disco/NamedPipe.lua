-- =============================================================================
-- NamedPipe.lua - Windows Named Pipe Client for Disco Flight Assistant
-- Version: 1.0
-- Deploy to: Saved Games\DCS\Scripts\Disco\NamedPipe.lua
--
-- Provides named pipe communication with Disco.exe.
-- Used by DiscoExport.lua for reliable transport without lua-socket.dll.
--
-- Uses FFI (LuaJIT) to call Windows kernel32.dll APIs.
-- Auto-reconnects on disconnection.
-- =============================================================================

local NamedPipe = {}

-- =============================================================================
--  Configuration
-- =============================================================================

local DEFAULT_BUFFER_SIZE = 16384  -- 16KB read buffer

-- Windows constants
local GENERIC_READ    = 0x80000000
local GENERIC_WRITE   = 0x40000000
local OPEN_EXISTING   = 3
local INVALID_HANDLE = -1
local ERROR_BROKEN_PIPE = 109
local ERROR_PIPE_BUSY = 231
local ERROR_FILE_NOT_FOUND = 2
local ERROR_PIPE_NOT_CONNECTED = 233
local ERROR_NO_DATA = 232  -- No data available (non-blocking read)
local PIPE_NOWAIT = 0x00000001
local WAIT_NAMED_PIPE = -1

-- =============================================================================
--  Internal State
-- =============================================================================

local recvPipeHandle = INVALID_HANDLE
local sendPipeHandle = INVALID_HANDLE
local bufferSize = DEFAULT_BUFFER_SIZE
local connected = false
local lastError = ""
local ffiAvailable = false
local ffi = nil
local kernel32 = nil

-- Pipe names (hardcoded)
local RECV_PIPE_NAME = "\\\\.\\pipe\\DiscoExport"   -- DCS → Disco
local SEND_PIPE_NAME = "\\\\.\\pipe\\DiscoCommand"  -- Disco → DCS

-- =============================================================================
--  FFI Check
-- =============================================================================

local function checkFFI()
    local ok, result = pcall(require, "ffi")
    if not ok then
        return false, "FFI not available"
    end
    ffi = result
    return true, nil
end

-- =============================================================================
--  FFI Declarations
-- =============================================================================

local function setupFFIDeclarations()
    if not ffi then return false end

    ffi.cdef[[
        // Windows types
        typedef void* HANDLE;
        typedef int BOOL;
        typedef unsigned long DWORD;
        typedef const char* LPCSTR;
        typedef char* LPSTR;
        typedef unsigned char* LPBYTE;

        // Basic types
        typedef unsigned char uint8_t;
        
        // File operations
        HANDLE CreateFileA(
            LPCSTR lpFileName,
            DWORD dwDesiredAccess,
            DWORD dwShareMode,
            void* lpSecurityAttributes,
            DWORD dwCreationDisposition,
            DWORD dwFlagsAndAttributes,
            void* hTemplateFile
        );

        BOOL ReadFile(
            HANDLE hFile,
            LPBYTE lpBuffer,
            DWORD nNumberOfBytesToRead,
            DWORD* lpNumberOfBytesRead,
            void* lpOverlapped
        );

        BOOL WriteFile(
            HANDLE hFile,
            const char* lpBuffer,
            DWORD nNumberOfBytesToWrite,
            DWORD* lpNumberOfBytesWritten,
            void* lpOverlapped
        );

        BOOL CloseHandle(HANDLE hObject);
        DWORD GetLastError(void);

        BOOL WaitNamedPipeA(
            LPCSTR lpNamedPipeName,
            DWORD nTimeOut
        );

        BOOL SetNamedPipeHandleState(
            HANDLE hNamedPipe,
            DWORD* lpMode,
            DWORD* lphMaxInstances,
            DWORD* lpwTimeout
        );
    ]]

    -- Try to load kernel32
    local ok, result = pcall(ffi.load, "kernel32")
    if not ok then
        lastError = "Failed to load kernel32.dll"
        return false
    end
    kernel32 = result

    return true
end

-- =============================================================================
--  Internal Functions
-- =============================================================================

local function logError(msg)
    lastError = msg
    -- Log to DCS if available
    if log and log.write then
        log.write("DISCO", log.ERROR, "NamedPipe: " .. msg)
    end
end

local function openPipe(name, forWrite)
    if not kernel32 then
        logError("FFI not initialized")
        return INVALID_HANDLE
    end

    local access = GENERIC_READ
    if forWrite then
        access = GENERIC_WRITE
    end

    -- Try to wait for pipe to be available
    kernel32.WaitNamedPipeA(name, 5000)  -- 5 second timeout

    local handle = kernel32.CreateFileA(
        name,
        access,
        0,      -- No sharing
        nil,    -- Security attributes
        OPEN_EXISTING,
        0,      -- No special flags
        nil     -- Template file
    )

    if handle == nil or handle == INVALID_HANDLE then
        local err = kernel32.GetLastError()
        if err == ERROR_FILE_NOT_FOUND then
            logError("Pipe not found: " .. name)
        elseif err == ERROR_ACCESS_DENIED then
            logError("Access denied to pipe: " .. name)
        else
            logError("Failed to open pipe " .. name .. " (error " .. err .. ")")
        end
        return INVALID_HANDLE
    end

    -- Set pipe to non-blocking mode (PIPE_NOWAIT)
    local mode = ffi.new("DWORD[1]", PIPE_NOWAIT)
    local setOk = kernel32.SetNamedPipeHandleState(handle, mode, nil, nil)
    if not setOk then
        local err = kernel32.GetLastError()
        logError("Failed to set pipe non-blocking " .. name .. " (error " .. err .. ")")
        kernel32.CloseHandle(handle)
        return INVALID_HANDLE
    end

    return handle
end

local function closePipe(handle)
    if handle ~= INVALID_HANDLE and kernel32 then
        kernel32.CloseHandle(handle)
    end
end

local function attemptReconnect()
    -- Close old handles
    closePipe(recvPipeHandle)
    closePipe(sendPipeHandle)
    recvPipeHandle = INVALID_HANDLE
    sendPipeHandle = INVALID_HANDLE

    -- Try to open send pipe first (Disco → DCS commands)
    sendPipeHandle = openPipe(SEND_PIPE_NAME, true)
    if sendPipeHandle == INVALID_HANDLE then
        return false
    end

    -- Try to open receive pipe (DCS → Disco telemetry)
    recvPipeHandle = openPipe(RECV_PIPE_NAME, false)
    if recvPipeHandle == INVALID_HANDLE then
        closePipe(sendPipeHandle)
        sendPipeHandle = INVALID_HANDLE
        return false
    end

    connected = true
    lastError = ""
    return true
end

-- =============================================================================
--  Public API
-- =============================================================================

-- Initialize named pipe connection
-- @param recvPipe: pipe name for DCS → Disco (default: "\\\\.\\pipe\\DiscoExport")
-- @param sendPipe: pipe name for Disco → DCS (default: "\\\\.\\pipe\\DiscoCommand")
-- @param readBufferSize: buffer size in bytes (default: 16384)
-- @return: true on success, false on failure
function NamedPipe.init(recvPipe, sendPipe, readBufferSize)
    -- Store pipe names
    if recvPipe and recvPipe ~= "" then
        RECV_PIPE_NAME = recvPipe
    end
    if sendPipe and sendPipe ~= "" then
        SEND_PIPE_NAME = sendPipe
    end
    if readBufferSize and readBufferSize > 0 then
        bufferSize = readBufferSize
    end

    -- Check FFI availability
    local ffiOk, ffiErr = checkFFI()
    if not ffiOk then
        logError(ffiErr)
        return false
    end

    -- Setup FFI declarations
    if not setupFFIDeclarations() then
        return false
    end

    -- Attempt initial connection
    if attemptReconnect() then
        return true
    end

    -- Initial connection failed - will retry on first read/write
    return false
end

-- Write data to send pipe (Disco → DCS)
-- @param data: string to write
-- @return: bytes written, or nil + error string
function NamedPipe.write(data)
    if not ffiAvailable or not kernel32 then
        return nil, "FFI not available"
    end

    if not connected then
        if not attemptReconnect() then
            return nil, "not connected"
        end
    end

    if sendPipeHandle == INVALID_HANDLE then
        return nil, "send pipe not open"
    end

    local bytesWritten = ffi.new("DWORD[1]")
    local ok = kernel32.WriteFile(
        sendPipeHandle,
        data,
        #data,
        bytesWritten,
        nil
    )

    if not ok then
        local err = kernel32.GetLastError()
        if err == ERROR_PIPE_NOT_CONNECTED or err == ERROR_BROKEN_PIPE then
            connected = false
            logError("Send pipe broken (error " .. err .. ")")
            -- Try to reconnect
            attemptReconnect()
            return nil, "pipe broken"
        end
        logError("Write failed (error " .. err .. ")")
        return nil, "write failed"
    end

    return bytesWritten[0]
end

-- Read command from receive pipe (DCS → Disco)
-- @return: command string, or nil if no data or not connected
function NamedPipe.read()
    if not ffiAvailable or not kernel32 then
        return nil
    end

    if not connected then
        if not attemptReconnect() then
            return nil
        end
    end

    if recvPipeHandle == INVALID_HANDLE then
        return nil
    end

    local buf = ffi.new("uint8_t[?]", bufferSize)
    local bytesRead = ffi.new("DWORD[1]")

    local ok = kernel32.ReadFile(
        recvPipeHandle,
        buf,
        bufferSize - 1,  -- Leave room for null terminator
        bytesRead,
        nil
    )

    if not ok then
        local err = kernel32.GetLastError()
        if err == ERROR_PIPE_NOT_CONNECTED or err == ERROR_BROKEN_PIPE then
            connected = false
            logError("Receive pipe broken (error " .. err .. ")")
            -- Try to reconnect
            attemptReconnect()
            return nil
        elseif err == ERROR_NO_DATA then
            -- Non-blocking read with no data available - normal condition
            return nil
        elseif err ~= ERROR_PIPE_BUSY then
            logError("Read failed (error " .. err .. ")")
        end
        return nil
    end

    if bytesRead[0] == 0 then
        return nil
    end

    -- Convert buffer to Lua string
    return ffi.string(buf, bytesRead[0])
end

-- Check if both pipes are connected
-- @return: boolean
function NamedPipe.isConnected()
    return connected
end

-- Close pipes gracefully
function NamedPipe.close()
    if not ffiAvailable or not kernel32 then
        return
    end

    closePipe(recvPipeHandle)
    closePipe(sendPipeHandle)
    recvPipeHandle = INVALID_HANDLE
    sendPipeHandle = INVALID_HANDLE
    connected = false
end

-- Get last error message
-- @return: string
function NamedPipe.getLastError()
    return lastError or ""
end

-- =============================================================================
--  Module Export
-- =============================================================================

return NamedPipe
