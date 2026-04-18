// =============================================================================
// disco-io/src/disco_io.cpp
// Public API facade implementation
// =============================================================================

#include "disco_io.h"

#include <cstring>
#include <iostream>
#include <string>

// nlohmann/json — fetched via FetchContent in CMake
#include <nlohmann/json.hpp>

using json = nlohmann::json;

namespace disco_io {

// ---------------------------------------------------------------------------
// init()
// ---------------------------------------------------------------------------

bool DiscoIO::init(const Config& cfg)
{
    // 1. Load control definitions from JSON
    std::string jsonPath = cfg.data_dir + "/" + cfg.aircraft + ".json";
    if (!registry_.load(jsonPath)) {
        std::cerr << "[disco-io] DiscoIO::init failed: could not load '" << jsonPath << "'\n";
        return false;
    }

    // 2. Set up command sender (→ DCS on import_port)
    if (!sender_.init(cfg.import_host, cfg.import_port)) {
        std::cerr << "[disco-io] DiscoIO::init failed: CommandSender could not open socket\n";
        return false;
    }

    // 3. Start UDP receiver (← DCS telemetry JSON on export_port)
    //    Skipped when receive_enabled == false (send-only / command-dispatch mode).
    if (cfg.receive_enabled) {
        if (!receiver_.start(cfg.listen_addr, cfg.export_port,
                             [this](const uint8_t* data, int len) {
                                 onDatagramReceived(data, len);
                             })) {
            std::cerr << "[disco-io] DiscoIO::init failed: UdpReceiver could not start\n";
            sender_.shutdown();
            return false;
        }
    }

    return true;
}

// ---------------------------------------------------------------------------
// shutdown()
// ---------------------------------------------------------------------------

void DiscoIO::shutdown()
{
    receiver_.stop();
    sender_.shutdown();
}

// ---------------------------------------------------------------------------
// command() — Disco → DCS
// 1. Looks up the InputDef for 'id' and sends CLICK <device_id> <command_id> <value>
// 2. If not found as an input, looks up as an ActionDef and executes all steps
//    using each step's pre-defined value (the 'value' parameter is ignored for actions).
// ---------------------------------------------------------------------------

void DiscoIO::command(const std::string& id, float value)
{
    // Try individual input first
    const InputDef* def = registry_.findInput(id);
    if (def) {
        sender_.clickDevice(def->device_id, def->command_id, value);
        return;
    }

    // Fall back to named action — execute each step in order
    const ActionDef* act = registry_.findAction(id);
    if (act) {
        for (const auto& step : act->steps) {
            const InputDef* step_def = registry_.findInput(step.input_id);
            if (step_def) {
                sender_.clickDevice(step_def->device_id, step_def->command_id, step.value);
            } else {
                std::cerr << "[disco-io] command: action '" << id
                          << "' step refers to unknown input '" << step.input_id << "'\n";
            }
        }
        return;
    }

    std::cerr << "[disco-io] command: unknown id '" << id << "' (not an input or action)\n";
}

// ---------------------------------------------------------------------------
// sendRaw() — forward raw string to DCS command port
// ---------------------------------------------------------------------------

void DiscoIO::sendRaw(const std::string& msg)
{
    sender_.sendRaw(msg);
}

// ---------------------------------------------------------------------------
// readFloat() — polled read from arg_values_ map
// ---------------------------------------------------------------------------

float DiscoIO::readFloat(const std::string& id) const
{
    const OutputDef* def = registry_.findOutput(id);
    if (!def || def->arg_number < 0) return 0.0f;

    std::lock_guard<std::mutex> lock(arg_mutex_);
    auto it = arg_values_.find(def->arg_number);
    return (it != arg_values_.end()) ? it->second : 0.0f;
}

// ---------------------------------------------------------------------------
// onArgChange() — register callback for output ID changes
// ---------------------------------------------------------------------------

void DiscoIO::onArgChange(const std::string& id, ArgCb cb)
{
    arg_callbacks_[id] = std::move(cb);
}

// ---------------------------------------------------------------------------
// rwrState() — thread-safe snapshot of latest RWR state
// ---------------------------------------------------------------------------

RwrState DiscoIO::rwrState() const
{
    std::lock_guard<std::mutex> lock(rwr_mutex_);
    return rwr_state_;
}

// ---------------------------------------------------------------------------
// onRwrUpdate() — register callback for RWR state changes
// ---------------------------------------------------------------------------

void DiscoIO::onRwrUpdate(RwrCb cb)
{
    std::lock_guard<std::mutex> lock(rwr_mutex_);
    rwr_callback_ = std::move(cb);
}

// ---------------------------------------------------------------------------
// onRwrData() — parse "rwr" JSON object and fire callback if state changed
// ---------------------------------------------------------------------------

void DiscoIO::onRwrData(const std::string& rwrJson)
{
    json obj;
    try {
        obj = json::parse(rwrJson);
    } catch (...) {
        return;
    }
    if (!obj.is_object()) return;

    RwrState s;
    s.bearing      = obj.value("bearing",  -1);
    s.launch       = obj.value("launch",   false);
    s.priority     = obj.value("priority", false);
    s.contacts     = obj.value("contacts", 0);
    s.priority_sym = obj.value("sym",      std::string{});
    s.threat_type  = obj.value("type",     -1);

    if (obj.contains("syms") && obj["syms"].is_array()) {
        for (const auto& el : obj["syms"]) {
            if (el.is_string()) {
                s.all_syms.push_back(el.get<std::string>());
            }
        }
    }

    RwrCb cb;
    {
        std::lock_guard<std::mutex> lock(rwr_mutex_);
        if (s.bearing      == rwr_state_.bearing      &&
            s.launch       == rwr_state_.launch        &&
            s.priority     == rwr_state_.priority      &&
            s.contacts     == rwr_state_.contacts      &&
            s.threat_type  == rwr_state_.threat_type   &&
            s.priority_sym == rwr_state_.priority_sym  &&
            s.all_syms     == rwr_state_.all_syms) {
            return;
        }
        rwr_state_ = s;
        cb = rwr_callback_;
    }
    if (cb) cb(s);
}

// ---------------------------------------------------------------------------
// flightState() — thread-safe snapshot of latest flight state
// ---------------------------------------------------------------------------

FlightState DiscoIO::flightState() const
{
    std::lock_guard<std::mutex> lock(flight_mutex_);
    return flight_state_;
}

// ---------------------------------------------------------------------------
// onFlightUpdate() — register callback for flight state changes
// ---------------------------------------------------------------------------

void DiscoIO::onFlightUpdate(FlightCb cb)
{
    std::lock_guard<std::mutex> lock(flight_mutex_);
    flight_callback_ = std::move(cb);
}

// ---------------------------------------------------------------------------
// onFlightData() — parse "flight" JSON object and fire callback if changed
// ---------------------------------------------------------------------------

void DiscoIO::onFlightData(const std::string& flightJson)
{
    json obj;
    try {
        obj = json::parse(flightJson);
    } catch (...) {
        return;
    }
    if (!obj.is_object()) return;

    FlightState s;
    s.ias  = obj.value("ias",  0.0f);
    s.tas  = obj.value("tas",  0.0f);
    s.mach = obj.value("mach", 0.0f);
    s.alt  = obj.value("alt",  0.0f);
    s.agl  = obj.value("agl",  0.0f);
    s.vs   = obj.value("vs",   0.0f);
    s.hdg  = obj.value("hdg",  0.0f);
    s.aoa  = obj.value("aoa",  0.0f);

    FlightCb cb;
    {
        std::lock_guard<std::mutex> lock(flight_mutex_);
        if (s.ias  == flight_state_.ias  &&
            s.tas  == flight_state_.tas  &&
            s.mach == flight_state_.mach &&
            s.alt  == flight_state_.alt  &&
            s.agl  == flight_state_.agl  &&
            s.vs   == flight_state_.vs   &&
            s.hdg  == flight_state_.hdg  &&
            s.aoa  == flight_state_.aoa) {
            return;
        }
        flight_state_ = s;
        cb = flight_callback_;
    }
    if (cb) cb(s);
}

// ---------------------------------------------------------------------------
// onDatagramReceived() — receive thread
// Parses incoming JSON telemetry from DiscoExport.lua.
// Expected format: {"t":..., "ac":"...", "args":{"2791":0.0, "2554":1.0}}
// ---------------------------------------------------------------------------

void DiscoIO::onDatagramReceived(const uint8_t* data, int len)
{
    if (!data || len <= 0) return;

    json root;
    try {
        root = json::parse(data, data + len);
    } catch (...) {
        // Not JSON — silently ignore (could be a stray UDP packet)
        return;
    }

    if (!root.is_object()) return;

    // Process the "args" section: {"arg_number_str": float_value, ...}
    if (root.contains("args") && root["args"].is_object()) {
        for (auto& [key, val] : root["args"].items()) {
            if (!val.is_number()) continue;
            try {
                int   arg_num = std::stoi(key);
                float f_val   = val.get<float>();
                onArgUpdate(arg_num, f_val);
            } catch (...) {
                // Malformed key — skip
            }
        }
    }

    // Process the "rwr" section
    if (root.contains("rwr") && root["rwr"].is_object()) {
        onRwrData(root["rwr"].dump());
    }

    // Process the "flight" section
    if (root.contains("flight") && root["flight"].is_object()) {
        onFlightData(root["flight"].dump());
    }
}

// ---------------------------------------------------------------------------
// onArgUpdate() — called for each updated arg_number/value pair
// Updates arg_values_ and fires any registered callbacks.
// ---------------------------------------------------------------------------

void DiscoIO::onArgUpdate(int arg_number, float value)
{
    // Update the value map
    {
        std::lock_guard<std::mutex> lock(arg_mutex_);
        arg_values_[arg_number] = value;
    }

    // Check for registered callbacks via the reverse arg→output map
    const OutputDef* def = registry_.findOutputByArg(arg_number);
    if (!def) return;

    auto cb_it = arg_callbacks_.find(def->id);
    if (cb_it == arg_callbacks_.end()) return;

    // Fire if value changed
    auto& prev = prev_arg_values_[def->id];
    if (prev != value) {
        prev = value;
        cb_it->second(def->id, value);
    }
}

} // namespace disco_io
