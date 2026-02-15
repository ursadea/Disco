# Subsystem 10: DCS Integration Layer

## Overview

The DCS Integration Layer provides a clean abstraction over DCS-BIOS, handling all communication with DCS World. It reads aircraft state and sends commands while remaining aircraft-agnostic—aircraft modules use this layer but don't implement it.

## Responsibilities

1. Establish and maintain connection to DCS-BIOS
2. Read aircraft state (continuously updated)
3. Write commands to aircraft systems
4. Handle connection failures gracefully
5. Provide state change notifications
6. Abstract DCS-BIOS protocol details from rest of system

## DCS-BIOS Protocol Overview

### Communication Model

DCS-BIOS uses UDP for bidirectional communication:

- **Export data** (DCS → Jester): Port 5010, broadcast updates
- **Commands** (Jester → DCS): Port 7778, send commands

### Message Formats

**Export Data (Binary):**
```
[Address: 2 bytes][Value: 2 bytes][Address][Value]...
```

**Commands (Text):**
```
CONTROL_NAME VALUE\n
```

### Example Flow

```
DCS broadcasts: [0x1234][0x0001]  # Gear handle position = DOWN
Jester sends: "GEAR_LEVER 0\n"     # Set gear to UP
DCS broadcasts: [0x1234][0x0000]  # Gear handle now UP
```

## Key Components

### 1. DCSConnection Class

**Purpose:** Manage UDP sockets and connection lifecycle

**Interface:**
```cpp
class DCSConnection {
public:
    DCSConnection(const std::string& host, int send_port, int receive_port);
    ~DCSConnection();
    
    bool Connect();
    void Disconnect();
    bool IsConnected() const;
    
    bool SendCommand(const std::string& control, const std::string& value);
    bool SendRawCommand(const std::string& command);
    
    // Called by receive thread to process incoming data
    void ProcessIncomingData(const uint8_t* data, size_t length);
    
private:
    void StartReceiveThread();
    void StopReceiveThread();
    void ReceiveLoop();
    
    std::string host_;
    int send_port_;
    int receive_port_;
    
    SOCKET send_socket_;
    SOCKET receive_socket_;
    
    std::atomic<bool> connected_;
    std::thread receive_thread_;
    std::atomic<bool> receiving_;
};
```

**Socket Setup (Windows):**
```cpp
bool DCSConnection::Connect() {
    WSADATA wsa_data;
    if (WSAStartup(MAKEWORD(2, 2), &wsa_data) != 0) {
        LOG_ERROR("WSAStartup failed");
        return false;
    }
    
    // Create send socket (UDP)
    send_socket_ = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (send_socket_ == INVALID_SOCKET) {
        LOG_ERROR("Failed to create send socket");
        return false;
    }
    
    // Create receive socket (UDP)
    receive_socket_ = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (receive_socket_ == INVALID_SOCKET) {
        LOG_ERROR("Failed to create receive socket");
        closesocket(send_socket_);
        return false;
    }
    
    // Bind receive socket to receive port
    sockaddr_in recv_addr{};
    recv_addr.sin_family = AF_INET;
    recv_addr.sin_port = htons(receive_port_);
    recv_addr.sin_addr.s_addr = INADDR_ANY;
    
    if (bind(receive_socket_, (sockaddr*)&recv_addr, sizeof(recv_addr)) == SOCKET_ERROR) {
        LOG_ERROR("Failed to bind receive socket to port " + std::to_string(receive_port_));
        closesocket(send_socket_);
        closesocket(receive_socket_);
        return false;
    }
    
    connected_ = true;
    StartReceiveThread();
    
    LOG_INFO("Connected to DCS-BIOS (send: " + std::to_string(send_port_) + 
             ", receive: " + std::to_string(receive_port_) + ")");
    return true;
}
```

**Send Command:**
```cpp
bool DCSConnection::SendCommand(const std::string& control, const std::string& value) {
    if (!connected_) return false;
    
    std::string command = control + " " + value + "\n";
    return SendRawCommand(command);
}

bool DCSConnection::SendRawCommand(const std::string& command) {
    sockaddr_in dest_addr{};
    dest_addr.sin_family = AF_INET;
    dest_addr.sin_port = htons(send_port_);
    inet_pton(AF_INET, host_.c_str(), &dest_addr.sin_addr);
    
    int sent = sendto(send_socket_, command.c_str(), command.length(), 0,
                      (sockaddr*)&dest_addr, sizeof(dest_addr));
    
    if (sent == SOCKET_ERROR) {
        LOG_ERROR("Failed to send command: " + command);
        return false;
    }
    
    LOG_DEBUG("Sent command: " + command);
    return true;
}
```

**Receive Thread:**
```cpp
void DCSConnection::ReceiveLoop() {
    const size_t BUFFER_SIZE = 4096;
    std::vector<uint8_t> buffer(BUFFER_SIZE);
    
    while (receiving_) {
        int received = recvfrom(receive_socket_, 
                               reinterpret_cast<char*>(buffer.data()),
                               BUFFER_SIZE, 0, nullptr, nullptr);
        
        if (received > 0) {
            ProcessIncomingData(buffer.data(), received);
        }
        else if (received == SOCKET_ERROR) {
            int error = WSAGetLastError();
            if (error != WSAEWOULDBLOCK && error != WSAEINTR) {
                LOG_ERROR("Socket receive error: " + std::to_string(error));
                break;
            }
        }
    }
}
```

### 2. DCSState Class

**Purpose:** Store current aircraft state from DCS-BIOS

**Design:**
```cpp
class DCSState {
public:
    // Update state from DCS-BIOS export data
    void UpdateFromExport(uint16_t address, uint16_t value);
    
    // Query current state
    uint16_t GetValue(uint16_t address) const;
    bool GetValue(uint16_t address, uint16_t& value) const;
    
    // Register for state change notifications
    using StateChangeCallback = std::function<void(uint16_t address, uint16_t old_value, uint16_t new_value)>;
    void Subscribe(uint16_t address, StateChangeCallback callback);
    void SubscribeRange(uint16_t start_addr, uint16_t end_addr, StateChangeCallback callback);
    
    // Bulk state access (for UI display)
    std::map<uint16_t, uint16_t> GetAllValues() const;
    
    // Debug
    void DumpState() const;
    
private:
    mutable std::shared_mutex state_mutex_;
    std::unordered_map<uint16_t, uint16_t> state_;
    
    std::mutex callback_mutex_;
    std::multimap<uint16_t, StateChangeCallback> callbacks_;
};
```

**Implementation:**
```cpp
void DCSState::UpdateFromExport(uint16_t address, uint16_t value) {
    uint16_t old_value = 0;
    bool changed = false;
    
    {
        std::unique_lock lock(state_mutex_);
        auto it = state_.find(address);
        if (it != state_.end()) {
            old_value = it->second;
            changed = (old_value != value);
            it->second = value;
        } else {
            state_[address] = value;
            changed = true;
        }
    }
    
    // Notify subscribers if value changed
    if (changed) {
        std::lock_guard<std::mutex> cb_lock(callback_mutex_);
        auto range = callbacks_.equal_range(address);
        for (auto it = range.first; it != range.second; ++it) {
            it->second(address, old_value, value);
        }
    }
}

uint16_t DCSState::GetValue(uint16_t address) const {
    std::shared_lock lock(state_mutex_);
    auto it = state_.find(address);
    return (it != state_.end()) ? it->second : 0;
}

void DCSState::Subscribe(uint16_t address, StateChangeCallback callback) {
    std::lock_guard<std::mutex> lock(callback_mutex_);
    callbacks_.insert({address, callback});
}
```

### 3. DCSManager Class

**Purpose:** High-level interface combining connection and state

**Interface:**
```cpp
class DCSManager {
public:
    DCSManager(ConfigManager& config);
    ~DCSManager();
    
    bool Initialize();
    void Shutdown();
    
    // Connection management
    bool Connect();
    void Disconnect();
    bool IsConnected() const;
    
    // Command execution
    bool ExecuteCommand(const std::string& control, const std::string& value);
    bool ExecuteCommandWithDelay(const std::string& control, const std::string& value, int delay_ms);
    
    // State queries
    uint16_t GetStateValue(uint16_t address) const;
    void SubscribeToState(uint16_t address, DCSState::StateChangeCallback callback);
    
    // Aircraft identification
    std::string GetCurrentAircraft() const;
    
    DCSState& GetState() { return state_; }
    
private:
    void OnDataReceived(const uint8_t* data, size_t length);
    void ParseExportData(const uint8_t* data, size_t length);
    
    ConfigManager& config_;
    std::unique_ptr<DCSConnection> connection_;
    DCSState state_;
    
    std::string current_aircraft_;
};
```

**Initialization:**
```cpp
bool DCSManager::Initialize() {
    std::string host = config_.Get<std::string>("dcs.host", "127.0.0.1");
    int send_port = config_.Get<int>("dcs.send_port", 7778);
    int receive_port = config_.Get<int>("dcs.receive_port", 5010);
    
    connection_ = std::make_unique<DCSConnection>(host, send_port, receive_port);
    
    return Connect();
}

bool DCSManager::Connect() {
    if (!connection_->Connect()) {
        LOG_ERROR("Failed to connect to DCS-BIOS");
        return false;
    }
    
    LOG_INFO("DCS-BIOS connection established");
    return true;
}
```

**Parse Export Data:**
```cpp
void DCSManager::ParseExportData(const uint8_t* data, size_t length) {
    // DCS-BIOS export format: [addr:2][value:2][addr:2][value:2]...
    size_t offset = 0;
    
    while (offset + 4 <= length) {
        uint16_t address = *reinterpret_cast<const uint16_t*>(data + offset);
        uint16_t value = *reinterpret_cast<const uint16_t*>(data + offset + 2);
        
        state_.UpdateFromExport(address, value);
        
        offset += 4;
    }
}
```

### 4. Aircraft Detection

**Purpose:** Identify which aircraft is currently loaded

Different aircraft send different sets of addresses. By monitoring which addresses are active, we can detect the aircraft:

```cpp
std::string DCSManager::GetCurrentAircraft() const {
    // F-4E specific address (example)
    if (state_.GetValue(0x1000) != 0) {
        return "f4e";
    }
    
    // F-14 specific address (example)
    if (state_.GetValue(0x2000) != 0) {
        return "f14";
    }
    
    return "unknown";
}
```

**Better approach:** Use DCS-BIOS's module metadata:

```cpp
// On connection, query DCS for active module
void DCSManager::DetectAircraft() {
    // DCS-BIOS sends module name in export stream header (aircraft-specific)
    // Parse and cache it
}
```

## Control Definitions

Each aircraft has a JSON file defining its controls:

**f4e_controls.json:**
```json
{
  "controls": {
    "GEAR_LEVER": {
      "address": 0x1234,
      "mask": 0x0001,
      "type": "set_state",
      "values": {
        "UP": "0",
        "DOWN": "1"
      }
    },
    "CANOPY_HANDLE": {
      "address": 0x1236,
      "type": "set_state",
      "values": {
        "OPEN": "1",
        "CLOSE": "0"
      }
    },
    "MASTER_ARM_SW": {
      "address": 0x1240,
      "type": "set_state",
      "values": {
        "ARM": "1",
        "SAFE": "0"
      }
    },
    "THROTTLE": {
      "address": 0x1250,
      "type": "variable",
      "min": 0,
      "max": 65535
    }
  }
}
```

**Control Loader:**
```cpp
class ControlDefinitions {
public:
    bool LoadFromFile(const std::string& filepath);
    
    struct Control {
        uint16_t address;
        uint16_t mask;
        std::string type;  // "set_state", "variable", "action"
        std::map<std::string, std::string> values;
        int min_value;
        int max_value;
    };
    
    const Control* GetControl(const std::string& name) const;
    std::vector<std::string> GetControlNames() const;
    
private:
    std::unordered_map<std::string, Control> controls_;
};
```

## Retry and Reconnection Logic

DCS can disconnect during loading, mission changes, or crashes:

```cpp
class DCSManager {
private:
    void MonitorConnection() {
        while (running_) {
            if (!connection_->IsConnected()) {
                LOG_WARNING("DCS connection lost, attempting reconnect...");
                
                int retry_count = 0;
                const int MAX_RETRIES = 5;
                
                while (retry_count < MAX_RETRIES && running_) {
                    std::this_thread::sleep_for(std::chrono::seconds(2));
                    
                    if (Connect()) {
                        LOG_INFO("Reconnected to DCS-BIOS");
                        
                        // Publish reconnection event
                        Event evt;
                        evt.type = EventType::DCS_RECONNECTED;
                        event_bus_.Publish(evt);
                        break;
                    }
                    
                    retry_count++;
                }
                
                if (retry_count >= MAX_RETRIES) {
                    LOG_ERROR("Failed to reconnect after " + std::to_string(MAX_RETRIES) + " attempts");
                }
            }
            
            std::this_thread::sleep_for(std::chrono::seconds(1));
        }
    }
};
```

## Command Validation

Before sending commands, validate they're appropriate for current aircraft state:

```cpp
bool DCSManager::ExecuteCommand(const std::string& control, const std::string& value) {
    // Check if we're connected
    if (!IsConnected()) {
        LOG_ERROR("Cannot execute command: not connected to DCS");
        return false;
    }
    
    // Validate control exists for current aircraft
    const auto* ctrl = control_defs_.GetControl(control);
    if (!ctrl) {
        LOG_ERROR("Unknown control: " + control);
        return false;
    }
    
    // Validate value
    if (ctrl->type == "set_state") {
        if (ctrl->values.find(value) == ctrl->values.end()) {
            LOG_ERROR("Invalid value '" + value + "' for control " + control);
            return false;
        }
    }
    else if (ctrl->type == "variable") {
        int val = std::stoi(value);
        if (val < ctrl->min_value || val > ctrl->max_value) {
            LOG_ERROR("Value out of range for control " + control);
            return false;
        }
    }
    
    // Send command
    return connection_->SendCommand(control, value);
}
```

## Testing Without DCS

For development without DCS running, create a mock:

```cpp
class MockDCSConnection : public DCSConnection {
public:
    bool Connect() override {
        connected_ = true;
        // Simulate some initial state
        SimulateState();
        return true;
    }
    
    bool SendCommand(const std::string& control, const std::string& value) override {
        LOG_INFO("MOCK: Would send " + control + " = " + value);
        
        // Simulate state change
        if (control == "GEAR_LEVER") {
            uint16_t val = (value == "1") ? 1 : 0;
            state_->UpdateFromExport(0x1234, val);
        }
        
        return true;
    }
    
private:
    void SimulateState() {
        // Simulate F-4E initial state
        state_->UpdateFromExport(0x1234, 0);  // Gear UP
        state_->UpdateFromExport(0x1236, 0);  // Canopy closed
        // ... etc
    }
};
```

## Implementation Steps

### Step 1: Basic UDP Connection (1 day)
- Windows socket setup
- Send/receive threads
- Connection monitoring

### Step 2: DCSState Class (1 day)
- State storage
- Update mechanism
- Subscriber pattern

### Step 3: Export Data Parsing (1 day)
- Binary protocol parsing
- State update on receive
- Logging for debugging

### Step 4: Command Sending (1 day)
- Command formatting
- Validation
- Error handling

### Step 5: Control Definitions (1 day)
- JSON schema for controls
- Loader implementation
- F-4E control definitions

### Step 6: Reconnection Logic (1 day)
- Connection monitoring
- Auto-reconnect
- Event notifications

### Step 7: Mock Implementation (1 day)
- Mock DCS for testing
- Simulated state changes

### Step 8: Integration Testing (1 day)
- Test with actual DCS
- Verify state updates
- Command execution validation

## Dependencies

### Required Libraries
- **Windows Sockets 2** (winsock2.h) - Network communication
- **nlohmann/json** - Control definitions

### Optional
- **Boost.Asio** (alternative to raw sockets, more portable)

## Testing Strategy

### Unit Tests
- State update logic
- Command validation
- Export data parsing

### Integration Tests
- Connect to mock DCS
- Send commands, verify mock state changes
- Test reconnection logic

### Manual Tests
- Run DCS with F-4E
- Connect Jester application
- Execute commands via debug UI
- Verify gear, canopy, switches respond
- Disconnect/reconnect during mission

## Deliverables

1. ✅ DCSConnection class (sockets, send/receive)
2. ✅ DCSState class (state storage, subscriptions)
3. ✅ DCSManager class (high-level API)
4. ✅ Control definitions JSON schema
5. ✅ F-4E control definitions
6. ✅ Mock DCS for testing
7. ✅ Reconnection logic
8. ✅ Unit tests
9. ✅ Integration tests

## Success Criteria

- Can connect to DCS-BIOS (or mock)
- Receives and parses export data
- State updates trigger callbacks
- Commands sent successfully
- Reconnects after disconnection
- All tests pass
- Can execute 10+ commands reliably

## Known Issues & Mitigations

### Issue: UDP Packet Loss
**Mitigation:** DCS-BIOS sends state periodically, missing packets self-correct

### Issue: Command Timing
**Mitigation:** Add delays between rapid commands if needed

### Issue: Port Conflicts
**Mitigation:** Allow port configuration, check availability on startup

## Next Steps

After DCS integration is complete:
1. Integrate with aircraft modules (use DCSManager API)
2. Connect to conversation layer (commands come from intent engine)
3. Add state monitoring for mode logic (e.g., "is gear already down?")

---

**Estimated Time:** 7-9 days  
**Priority:** Critical (needed for end-to-end testing)
