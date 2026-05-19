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

namespace {

template <typename Callback, typename... Args>
void invokeNoThrow(const char* name, const Callback& cb, Args&&... args)
{
    if (!cb) return;
    try {
        cb(std::forward<Args>(args)...);
    } catch (const std::exception& e) {
        std::cerr << "[disco-io] callback '" << name << "' threw exception: " << e.what() << "\n";
    } catch (...) {
        std::cerr << "[disco-io] callback '" << name << "' threw unknown exception\n";
    }
}

} // namespace

// ---------------------------------------------------------------------------
// init()
// ---------------------------------------------------------------------------

bool DiscoIO::init(const Config& cfg)
{
    // HIGH-4 fix: guard against double-init.
    if (initialized_) {
        std::cerr << "[disco-io] DiscoIO::init called twice — call shutdown() first\n";
        return false;
    }

    // 0. Validate aircraft name — reject path traversal characters.
    //    The name is used directly in a file path: data_dir + "/" + aircraft + ".json"
    const auto& ac = cfg.aircraft;
    if (ac.empty() ||
        ac.find("..") != std::string::npos ||
        ac.find('/')  != std::string::npos ||
        ac.find('\\') != std::string::npos) {
        std::cerr << "[disco-io] DiscoIO::init failed: invalid aircraft name '" << ac << "'\n";
        return false;
    }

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

    initialized_ = true;
    return true;
}

// ---------------------------------------------------------------------------
// shutdown()
// ---------------------------------------------------------------------------

void DiscoIO::shutdown()
{
    receiver_.stop();
    sender_.shutdown();
    initialized_ = false;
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
        // MED-4: std::cout blocks the command path — use debug logging instead
        // std::cout removed — command dispatch is now lock-free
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
    // arg_mutex_ now owns arg_callbacks_ (see CRIT-2 fix in disco_io.h)
    std::lock_guard<std::mutex> lock(arg_mutex_);
    arg_callbacks_[id] = std::move(cb);
}

// ---------------------------------------------------------------------------
// RWR — state getter + callback registration
// ---------------------------------------------------------------------------

RwrState DiscoIO::rwrState() const
{
    std::lock_guard<std::mutex> lock(rwr_mutex_);
    return rwr_state_;
}

void DiscoIO::onRwrUpdate(RwrCb cb)
{
    std::lock_guard<std::mutex> lock(rwr_mutex_);
    rwr_callback_ = std::move(cb);
}

// ---------------------------------------------------------------------------
// Flight — state getter + callback registration
// ---------------------------------------------------------------------------

FlightState DiscoIO::flightState() const
{
    std::lock_guard<std::mutex> lock(flight_mutex_);
    return flight_state_;
}

void DiscoIO::onFlightUpdate(FlightCb cb)
{
    std::lock_guard<std::mutex> lock(flight_mutex_);
    flight_callback_ = std::move(cb);
}

// ---------------------------------------------------------------------------
// Nav — state getter + callback registration
// ---------------------------------------------------------------------------

NavState DiscoIO::navState() const
{
    std::lock_guard<std::mutex> lock(nav_mutex_);
    return nav_state_;
}

void DiscoIO::onNavUpdate(NavCb cb)
{
    std::lock_guard<std::mutex> lock(nav_mutex_);
    nav_callback_ = std::move(cb);
}

// ---------------------------------------------------------------------------
// Engine — state getter + callback registration
// ---------------------------------------------------------------------------

EngineState DiscoIO::engineState() const
{
    std::lock_guard<std::mutex> lock(engine_mutex_);
    return engine_state_;
}

void DiscoIO::onEngineUpdate(EngineCb cb)
{
    std::lock_guard<std::mutex> lock(engine_mutex_);
    engine_callback_ = std::move(cb);
}

// ---------------------------------------------------------------------------
// Mech — state getter + callback registration
// ---------------------------------------------------------------------------

MechState DiscoIO::mechState() const
{
    std::lock_guard<std::mutex> lock(mech_mutex_);
    return mech_state_;
}

void DiscoIO::onMechUpdate(MechCb cb)
{
    std::lock_guard<std::mutex> lock(mech_mutex_);
    mech_callback_ = std::move(cb);
}

// ---------------------------------------------------------------------------
// Weapons — state getter + callback registration
// ---------------------------------------------------------------------------

WeaponsState DiscoIO::weaponsState() const
{
    std::lock_guard<std::mutex> lock(weapons_mutex_);
    return weapons_state_;
}

void DiscoIO::onWeaponsUpdate(WeaponsCb cb)
{
    std::lock_guard<std::mutex> lock(weapons_mutex_);
    weapons_callback_ = std::move(cb);
}

// ---------------------------------------------------------------------------
// Warnings — state getter + callback registration
// ---------------------------------------------------------------------------

WarningsState DiscoIO::warningsState() const
{
    std::lock_guard<std::mutex> lock(warnings_mutex_);
    return warnings_state_;
}

void DiscoIO::onWarningsUpdate(WarningsCb cb)
{
    std::lock_guard<std::mutex> lock(warnings_mutex_);
    warnings_callback_ = std::move(cb);
}

// ---------------------------------------------------------------------------
// Position — state getter + callback registration
// ---------------------------------------------------------------------------

PositionState DiscoIO::positionState() const
{
    std::lock_guard<std::mutex> lock(position_mutex_);
    return position_state_;
}

void DiscoIO::onPositionUpdate(PositionCb cb)
{
    std::lock_guard<std::mutex> lock(position_mutex_);
    position_callback_ = std::move(cb);
}

// ---------------------------------------------------------------------------
// Contacts — state getter + callback registration
// ---------------------------------------------------------------------------

ContactsState DiscoIO::contactsState() const
{
    std::lock_guard<std::mutex> lock(contacts_mutex_);
    return contacts_state_;
}

void DiscoIO::onContactsUpdate(ContactsCb cb)
{
    std::lock_guard<std::mutex> lock(contacts_mutex_);
    contacts_callback_ = std::move(cb);
}

// ===========================================================================
// Private parse handlers
// ===========================================================================

// ---------------------------------------------------------------------------
// onRwrData() — parse "rwr" JSON object and fire callback if state changed
// ---------------------------------------------------------------------------

void DiscoIO::onRwrData(const json& obj)
{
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
        bool changed = !rwr_initialized_ ||
            s.bearing      != rwr_state_.bearing      ||
            s.launch       != rwr_state_.launch        ||
            s.priority     != rwr_state_.priority      ||
            s.contacts     != rwr_state_.contacts      ||
            s.threat_type  != rwr_state_.threat_type   ||
            s.priority_sym != rwr_state_.priority_sym  ||
            s.all_syms     != rwr_state_.all_syms;
        if (!changed) return;
        rwr_state_       = s;
        rwr_initialized_ = true;
        cb = rwr_callback_;
    }
    invokeNoThrow("onRwrUpdate", cb, s);
}

// ---------------------------------------------------------------------------
// onFlightData() — parse "flight" JSON object and fire callback if changed
// ---------------------------------------------------------------------------

void DiscoIO::onFlightData(const json& obj)
{
    if (!obj.is_object()) return;

    FlightState s;
    // Core airspeed / altitude
    s.ias       = obj.value("ias",       0.0f);
    s.tas       = obj.value("tas",       0.0f);
    s.mach      = obj.value("mach",      0.0f);
    s.alt       = obj.value("alt",       0.0f);
    s.agl       = obj.value("agl",       0.0f);
    s.vs        = obj.value("vs",        0.0f);
    s.hdg       = obj.value("hdg",       0.0f);
    s.aoa       = obj.value("aoa",       0.0f);
    // Attitude
    s.pitch     = obj.value("pitch",     0.0f);
    s.bank      = obj.value("bank",      0.0f);
    s.yaw       = obj.value("yaw",       0.0f);
    // Sideslip
    s.sideslip  = obj.value("sideslip",  0.0f);
    s.slip_ball = obj.value("slip_ball", 0.0f);
    // G forces
    s.gx        = obj.value("gx",        0.0f);
    s.gy        = obj.value("gy",        0.0f);
    s.gz        = obj.value("gz",        0.0f);
    // Velocity vector
    s.vx        = obj.value("vx",        0.0f);
    s.vy        = obj.value("vy",        0.0f);
    s.vz        = obj.value("vz",        0.0f);
    // Wind vector
    s.wx        = obj.value("wx",        0.0f);
    s.wy        = obj.value("wy",        0.0f);
    s.wz        = obj.value("wz",        0.0f);

    FlightCb cb;
    {
        std::lock_guard<std::mutex> lock(flight_mutex_);
        bool changed = !flight_initialized_ ||
            s.ias       != flight_state_.ias       ||
            s.tas       != flight_state_.tas       ||
            s.mach      != flight_state_.mach      ||
            s.alt       != flight_state_.alt       ||
            s.agl       != flight_state_.agl       ||
            s.vs        != flight_state_.vs        ||
            s.hdg       != flight_state_.hdg       ||
            s.aoa       != flight_state_.aoa       ||
            s.pitch     != flight_state_.pitch     ||
            s.bank      != flight_state_.bank      ||
            s.yaw       != flight_state_.yaw       ||
            s.sideslip  != flight_state_.sideslip  ||
            s.slip_ball != flight_state_.slip_ball ||
            s.gx        != flight_state_.gx        ||
            s.gy        != flight_state_.gy        ||
            s.gz        != flight_state_.gz        ||
            s.vx        != flight_state_.vx        ||
            s.vy        != flight_state_.vy        ||
            s.vz        != flight_state_.vz        ||
            s.wx        != flight_state_.wx        ||
            s.wy        != flight_state_.wy        ||
            s.wz        != flight_state_.wz;
        if (!changed) return;
        flight_state_       = s;
        flight_initialized_ = true;
        cb = flight_callback_;
    }
    invokeNoThrow("onFlightUpdate", cb, s);
}

// ---------------------------------------------------------------------------
// onNavData() — parse "nav" JSON object and fire callback if changed
// ---------------------------------------------------------------------------

void DiscoIO::onNavData(const json& obj)
{
    if (!obj.is_object()) return;

    NavState s;
    s.hsi_hdg     = obj.value("hsi_hdg",     0.0f);
    s.hsi_course  = obj.value("hsi_course",  0.0f);
    s.hsi_bearing = obj.value("hsi_bearing", 0.0f);
    s.hsi_dev     = obj.value("hsi_dev",     0.0f);
    s.glide_dev   = obj.value("glide_dev",   0.0f);
    s.side_dev    = obj.value("side_dev",    0.0f);
    s.radar_alt   = obj.value("radar_alt",   0.0f);
    s.baro_mmhg   = obj.value("baro_mmhg",   0.0f);
    s.mode        = obj.value("mode",        std::string{});
    s.submode     = obj.value("submode",     std::string{});
    s.acs         = obj.value("acs",         std::string{});
    s.wp_num      = obj.value("wp_num",      0);
    s.wp_speed    = obj.value("wp_speed",    0.0f);
    s.wp_action   = obj.value("wp_action",   std::string{});

    NavCb cb;
    {
        std::lock_guard<std::mutex> lock(nav_mutex_);
        bool changed = !nav_initialized_ ||
            s.hsi_hdg     != nav_state_.hsi_hdg     ||
            s.hsi_course  != nav_state_.hsi_course  ||
            s.hsi_bearing != nav_state_.hsi_bearing ||
            s.hsi_dev     != nav_state_.hsi_dev     ||
            s.glide_dev   != nav_state_.glide_dev   ||
            s.side_dev    != nav_state_.side_dev    ||
            s.radar_alt   != nav_state_.radar_alt   ||
            s.baro_mmhg   != nav_state_.baro_mmhg   ||
            s.mode        != nav_state_.mode        ||
            s.submode     != nav_state_.submode     ||
            s.acs         != nav_state_.acs         ||
            s.wp_num      != nav_state_.wp_num      ||
            s.wp_speed    != nav_state_.wp_speed    ||
            s.wp_action   != nav_state_.wp_action;
        if (!changed) return;
        nav_state_       = s;
        nav_initialized_ = true;
        cb = nav_callback_;
    }
    invokeNoThrow("onNavUpdate", cb, s);
}

// ---------------------------------------------------------------------------
// onEngineData() — parse "engine" JSON object and fire callback if changed
// ---------------------------------------------------------------------------

void DiscoIO::onEngineData(const json& obj)
{
    if (!obj.is_object()) return;

    EngineState s;
    s.rpm_l       = obj.value("rpm_l",       0.0f);
    s.rpm_r       = obj.value("rpm_r",       0.0f);
    s.temp_l      = obj.value("temp_l",      0.0f);
    s.temp_r      = obj.value("temp_r",      0.0f);
    s.fuel_flow_l = obj.value("fuel_flow_l", 0.0f);
    s.fuel_flow_r = obj.value("fuel_flow_r", 0.0f);
    s.hyd_l       = obj.value("hyd_l",       0.0f);
    s.hyd_r       = obj.value("hyd_r",       0.0f);
    s.fuel_int    = obj.value("fuel_int",    0.0f);
    s.fuel_ext    = obj.value("fuel_ext",    0.0f);

    EngineCb cb;
    {
        std::lock_guard<std::mutex> lock(engine_mutex_);
        bool changed = !engine_initialized_ ||
            s.rpm_l       != engine_state_.rpm_l       ||
            s.rpm_r       != engine_state_.rpm_r       ||
            s.temp_l      != engine_state_.temp_l      ||
            s.temp_r      != engine_state_.temp_r      ||
            s.fuel_flow_l != engine_state_.fuel_flow_l ||
            s.fuel_flow_r != engine_state_.fuel_flow_r ||
            s.hyd_l       != engine_state_.hyd_l       ||
            s.hyd_r       != engine_state_.hyd_r       ||
            s.fuel_int    != engine_state_.fuel_int    ||
            s.fuel_ext    != engine_state_.fuel_ext;
        if (!changed) return;
        engine_state_       = s;
        engine_initialized_ = true;
        cb = engine_callback_;
    }
    invokeNoThrow("onEngineUpdate", cb, s);
}

// ---------------------------------------------------------------------------
// onMechData() — parse "mech" JSON object and fire callback if changed
// ---------------------------------------------------------------------------

void DiscoIO::onMechData(const json& obj)
{
    if (!obj.is_object()) return;

    MechState s;
    s.gear       = obj.value("gear",       0.0f);
    s.flaps      = obj.value("flaps",      0.0f);
    s.speedbrake = obj.value("speedbrake", 0.0f);
    s.hook       = obj.value("hook",       0.0f);
    s.canopy     = obj.value("canopy",     0.0f);
    s.elev_l     = obj.value("elev_l",     0.0f);
    s.elev_r     = obj.value("elev_r",     0.0f);
    s.ail_l      = obj.value("ail_l",      0.0f);
    s.ail_r      = obj.value("ail_r",      0.0f);
    s.rudder     = obj.value("rudder",     0.0f);

    MechCb cb;
    {
        std::lock_guard<std::mutex> lock(mech_mutex_);
        bool changed = !mech_initialized_ ||
            s.gear       != mech_state_.gear       ||
            s.flaps      != mech_state_.flaps      ||
            s.speedbrake != mech_state_.speedbrake ||
            s.hook       != mech_state_.hook       ||
            s.canopy     != mech_state_.canopy     ||
            s.elev_l     != mech_state_.elev_l     ||
            s.elev_r     != mech_state_.elev_r     ||
            s.ail_l      != mech_state_.ail_l      ||
            s.ail_r      != mech_state_.ail_r      ||
            s.rudder     != mech_state_.rudder;
        if (!changed) return;
        mech_state_       = s;
        mech_initialized_ = true;
        cb = mech_callback_;
    }
    invokeNoThrow("onMechUpdate", cb, s);
}

// ---------------------------------------------------------------------------
// onWeaponsData() — parse "weapons" JSON object and fire callback if changed
// ---------------------------------------------------------------------------

void DiscoIO::onWeaponsData(const json& obj)
{
    if (!obj.is_object()) return;

    WeaponsState s;
    s.station = obj.value("station", 0);
    s.cannon  = obj.value("cannon",  0);
    s.chaff   = obj.value("chaff",   0);
    s.flare   = obj.value("flare",   0);

    WeaponsCb cb;
    {
        std::lock_guard<std::mutex> lock(weapons_mutex_);
        bool changed = !weapons_initialized_ ||
            s.station != weapons_state_.station ||
            s.cannon  != weapons_state_.cannon  ||
            s.chaff   != weapons_state_.chaff   ||
            s.flare   != weapons_state_.flare;
        if (!changed) return;
        weapons_state_       = s;
        weapons_initialized_ = true;
        cb = weapons_callback_;
    }
    invokeNoThrow("onWeaponsUpdate", cb, s);
}

// ---------------------------------------------------------------------------
// onWarningsData() — parse "warnings" JSON object and fire callback if changed
// ---------------------------------------------------------------------------

void DiscoIO::onWarningsData(const json& obj)
{
    if (!obj.is_object()) return;

    WarningsState s;
    s.master_warn = obj.value("master_warn", false);
    s.ap_on       = obj.value("ap_on",       false);
    s.canopy_open = obj.value("canopy_open", false);
    s.stall       = obj.value("stall",       false);
    s.gear_fail   = obj.value("gear_fail",   false);
    s.radar_fail  = obj.value("radar_fail",  false);
    s.eng_l_fail  = obj.value("eng_l_fail",  false);
    s.eng_r_fail  = obj.value("eng_r_fail",  false);

    WarningsCb cb;
    {
        std::lock_guard<std::mutex> lock(warnings_mutex_);
        bool changed = !warnings_initialized_ ||
            s.master_warn != warnings_state_.master_warn ||
            s.ap_on       != warnings_state_.ap_on       ||
            s.canopy_open != warnings_state_.canopy_open ||
            s.stall       != warnings_state_.stall       ||
            s.gear_fail   != warnings_state_.gear_fail   ||
            s.radar_fail  != warnings_state_.radar_fail  ||
            s.eng_l_fail  != warnings_state_.eng_l_fail  ||
            s.eng_r_fail  != warnings_state_.eng_r_fail;
        if (!changed) return;
        warnings_state_       = s;
        warnings_initialized_ = true;
        cb = warnings_callback_;
    }
    invokeNoThrow("onWarningsUpdate", cb, s);
}

// ---------------------------------------------------------------------------
// onPositionData() — parse "position" JSON object and fire callback if changed
// ---------------------------------------------------------------------------

void DiscoIO::onPositionData(const json& obj)
{
    if (!obj.is_object()) return;

    PositionState s;
    s.lat       = obj.value("lat",       0.0f);
    s.lon       = obj.value("lon",       0.0f);
    s.unit      = obj.value("unit",      std::string{});
    s.group     = obj.value("group",     std::string{});
    s.coalition = obj.value("coalition", 0);
    s.radar_on  = obj.value("radar_on",  false);

    PositionCb cb;
    {
        std::lock_guard<std::mutex> lock(position_mutex_);
        bool changed = !position_initialized_ ||
            s.lat       != position_state_.lat       ||
            s.lon       != position_state_.lon       ||
            s.unit      != position_state_.unit      ||
            s.group     != position_state_.group     ||
            s.coalition != position_state_.coalition ||
            s.radar_on  != position_state_.radar_on;
        if (!changed) return;
        position_state_       = s;
        position_initialized_ = true;
        cb = position_callback_;
    }
    invokeNoThrow("onPositionUpdate", cb, s);
}

// ---------------------------------------------------------------------------
// onContactsData() — parse "contacts" JSON array and fire callback if changed.
// Contacts are rate-limited to 1 Hz in Lua; always fire when section is present.
// ---------------------------------------------------------------------------

void DiscoIO::onContactsData(const json& arr)
{
    if (!arr.is_array()) return;

    ContactsState s;
    s.contacts.reserve(arr.size());
    for (const auto& el : arr) {
        if (!el.is_object()) continue;
        ContactEntry c;
        c.id        = el.value("id",   0);
        c.name      = el.value("name", std::string{});
        c.coalition = el.value("coal", 0);
        c.hdg       = el.value("hdg",  0.0f);
        c.alt       = el.value("alt",  0.0f);
        c.lat       = el.value("lat",  0.0f);
        c.lon       = el.value("lon",  0.0f);
        c.dist      = el.value("dist", 0.0f);
        s.contacts.push_back(std::move(c));
    }

    ContactsCb cb;
    {
        std::lock_guard<std::mutex> lock(contacts_mutex_);
        contacts_state_ = s;
        cb = contacts_callback_;
    }
    invokeNoThrow("onContactsUpdate", cb, s);
}

// ---------------------------------------------------------------------------
// onDatagramReceived() — receive thread
// Parses incoming JSON telemetry from DiscoExport.lua (20 Hz, port 7779).
//
// Packet structure (all sections present every frame; contacts at 1 Hz):
//   {
//     "t": <model_time>,
//     "ac": "<aircraft_type>",
//     "flight": { ... 22 fields ... },
//     "nav":    { ... 14 fields ... },
//     "engine": { ... 10 fields ... },
//     "mech":   { ... 10 fields ... },
//     "weapons":{ ... 4  fields ... },
//     "warnings":{ ... 8 fields ... },
//     "position":{ ... 6 fields ... },
//     "args":   { "<arg_num>": <float>, ... },       -- delta-only
//     "contacts":[{ ... }, ...],                     -- 1 Hz when enabled
//     "rwr":    { ... }                              -- when RWR active
//   }
// ---------------------------------------------------------------------------

void DiscoIO::onDatagramReceived(const uint8_t* data, int len)
{
    if (!data || len <= 0) return;

    // Reject oversized datagrams before parsing.
    // Legitimate DCS telemetry packets are well under 32 KB; anything larger
    // is malformed or a deliberate flood and should not reach json::parse.
    static constexpr int kMaxPacketBytes = 32 * 1024;
    if (len > kMaxPacketBytes) {
        std::cerr << "[disco-io] dropping oversized datagram (" << len << " bytes)\n";
        return;
    }

    json root;
    try {
        root = json::parse(data, data + len);
    } catch (...) {
        // Not JSON — silently ignore (could be a stray UDP packet)
        return;
    }

    if (!root.is_object()) return;

    // "args" — cockpit arg deltas: {"<arg_number>": <float>, ...}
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

    // "flight" — airspeed, altitude, attitude, G forces, velocity vectors
    if (root.contains("flight") && root["flight"].is_object()) {
        onFlightData(root["flight"]);
    }

    // "nav" — HSI, ILS, nav mode, waypoints
    if (root.contains("nav") && root["nav"].is_object()) {
        onNavData(root["nav"]);
    }

    // "engine" — RPM, EGT, fuel flow, hydraulics, fuel quantities
    if (root.contains("engine") && root["engine"].is_object()) {
        onEngineData(root["engine"]);
    }

    // "mech" — gear, flaps, speedbrake, hook, canopy, control surfaces
    if (root.contains("mech") && root["mech"].is_object()) {
        onMechData(root["mech"]);
    }

    // "weapons" — weapon stations, cannon shells, chaff, flares
    if (root.contains("weapons") && root["weapons"].is_object()) {
        onWeaponsData(root["weapons"]);
    }

    // "warnings" — master caution panel flags
    if (root.contains("warnings") && root["warnings"].is_object()) {
        onWarningsData(root["warnings"]);
    }

    // "position" — geodetic position, unit identity, coalition
    if (root.contains("position") && root["position"].is_object()) {
        onPositionData(root["position"]);
    }

    // "contacts" — nearby aircraft array (1 Hz, up to 20 contacts within 20nm)
    if (root.contains("contacts") && root["contacts"].is_array()) {
        onContactsData(root["contacts"]);
    }

    // "rwr" — ALR-46 RWR display state
    if (root.contains("rwr") && root["rwr"].is_object()) {
        onRwrData(root["rwr"]);
    }
}

// ---------------------------------------------------------------------------
// onArgUpdate() — called for each updated arg_number/value pair
// Updates arg_values_ and fires any registered callbacks.
// ---------------------------------------------------------------------------

void DiscoIO::onArgUpdate(int arg_number, float value)
{
    // Update the raw value map.
    {
        std::lock_guard<std::mutex> lock(arg_mutex_);
        arg_values_[arg_number] = value;
    }

    // Registry lookup is lock-free: the registry is read-only after init().
    const OutputDef* def = registry_.findOutputByArg(arg_number);
    if (!def) return;

    // P2-C: copy the output ID into a local string immediately after the
    // registry lookup, before any lock is taken.  This future-proofs against
    // a registry reload that could invalidate the pointer while we wait.
    const std::string output_id = def->id;

    // Check for registered callbacks.
    // arg_mutex_ now covers arg_callbacks_ and prev_arg_values_ (CRIT-2 fix):
    // holding one lock for both the prev-value check and the callback retrieval
    // closes the TOCTOU gap that previously allowed a duplicate callback fire.
    ArgCb cb;
    bool  changed = false;
    {
        std::lock_guard<std::mutex> lock(arg_mutex_);
        auto cb_it = arg_callbacks_.find(output_id);
        if (cb_it != arg_callbacks_.end()) {
            auto prev_it = prev_arg_values_.find(output_id);
            if (prev_it == prev_arg_values_.end() || prev_it->second != value) {
                prev_arg_values_[output_id] = value;
                cb      = cb_it->second;
                changed = true;
            }
        }
    }

    if (changed) {
        invokeNoThrow("onArgChange", cb, output_id, value);
    }
}

} // namespace disco_io
