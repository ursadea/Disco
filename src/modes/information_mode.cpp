#include "modes/information_mode.h"
#include "dcs/DiscoExportInterface.h"
#include <sstream>
#include <iomanip>
#include <cmath>
#include <algorithm>

namespace disco {

InformationMode::InformationMode(DiscoExportInterface* exportInterface)
    : dcs_(exportInterface)
{
    InitializeHandlers();
}

void InformationMode::InitializeHandlers() {
    queryHandlers_["fuel"]     = [this]() { return QueryFuel(); };
    queryHandlers_["speed"]    = [this]() { return QuerySpeed(); };
    queryHandlers_["airspeed"] = [this]() { return QuerySpeed(); };
    queryHandlers_["velocity"] = [this]() { return QuerySpeed(); };
    queryHandlers_["altitude"] = [this]() { return QueryAltitude(); };
    queryHandlers_["alt"]      = [this]() { return QueryAltitude(); };
    queryHandlers_["heading"]  = [this]() { return QueryHeading(); };
    queryHandlers_["vertical"] = [this]() { return QueryVerticalSpeed(); };
    queryHandlers_["climb"]    = [this]() { return QueryVerticalSpeed(); };
    queryHandlers_["g"]        = [this]() { return QueryGForce(); };
    queryHandlers_["gforce"]   = [this]() { return QueryGForce(); };
    queryHandlers_["engines"]  = [this]() { return QueryEngines(); };
    queryHandlers_["engine"]   = [this]() { return QueryEngines(); };
    queryHandlers_["aircraft"] = [this]() { return QueryAircraft(); };
    queryHandlers_["aoa"]      = [this]() { return QueryAoA(); };
    queryHandlers_["gear"]     = [this]() { return QueryGear(); };
    queryHandlers_["warnings"] = [this]() { return QueryWarnings(); };
    queryHandlers_["warning"]  = [this]() { return QueryWarnings(); };
    queryHandlers_["weapons"]  = [this]() { return QueryWeapons(); };
    queryHandlers_["weapon"]   = [this]() { return QueryWeapons(); };
    queryHandlers_["wind"]     = [this]() { return QueryWind(); };
    queryHandlers_["status"]   = [this]() { return QueryStatus(); };
}

bool InformationMode::CanHandleQuery(const std::string& subject) const {
    std::string lower = subject;
    std::transform(lower.begin(), lower.end(), lower.begin(), ::tolower);
    return queryHandlers_.count(lower) > 0;
}

std::string InformationMode::ProcessQuery(const std::string& subject) {
    if (!dcs_) {
        return "DCS connection not available.";
    }
    
    if (!dcs_->IsConnected()) {
        return "Not connected to DCS.";
    }
    
    std::string lower = subject;
    std::transform(lower.begin(), lower.end(), lower.begin(), ::tolower);
    
    auto it = queryHandlers_.find(lower);
    if (it != queryHandlers_.end()) {
        return it->second();
    }
    
    return "I don't understand that query.";
}

// ============================================================================
//  Response rotation helper
// ============================================================================

std::string InformationMode::Pick(const std::vector<std::string>& options) const {
    if (options.empty()) return "";
    return options[static_cast<std::size_t>(responseCounter_++) % options.size()];
}

// ============================================================================
//  Query Handlers
// ============================================================================

std::string InformationMode::QueryFuel() {
    auto state = dcs_->GetCurrentState();

    int internalLbs = KilogramsToPounds(state.fuel_int_kg);
    int externalLbs = KilogramsToPounds(state.fuel_ext_kg);
    int totalLbs    = internalLbs + externalLbs;

    std::ostringstream oss;

    if (externalLbs > 0) {
        oss << Pick({
            "Fuel: ",
            "Fuel state: ",
            "Showing "
        }) << totalLbs << " pounds total. "
           << internalLbs << " internal, " << externalLbs << " external.";
    } else {
        oss << Pick({
            "Fuel: ",
            "Fuel state: ",
            "Showing "
        }) << internalLbs << " pounds internal.";
    }

    if (totalLbs < 2000) {
        oss << Pick({
            " Fuel is low.",
            " Bingo fuel.",
            " We're low on gas."
        });
    }

    return oss.str();
}

std::string InformationMode::QuerySpeed() {
    auto state = dcs_->GetCurrentState();

    int   iasKnots = MetersPerSecToKnots(state.ias_ms);
    int   tasKnots = MetersPerSecToKnots(state.tas_ms);
    float mach     = state.mach;

    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2);

    int variant = responseCounter_++ % 3;
    switch (variant) {
    case 0:
        oss << "Speed: " << iasKnots << " knots indicated, mach " << mach << ".";
        break;
    case 1:
        oss << "IAS " << iasKnots << " knots, TAS " << tasKnots
            << " knots, mach " << mach << ".";
        break;
    default:
        oss << "We're doing " << iasKnots << " knots indicated, mach " << mach << ".";
        break;
    }

    return oss.str();
}

std::string InformationMode::QueryAltitude() {
    auto state = dcs_->GetCurrentState();

    int altFeet      = MetersToFeet(state.alt_msl);
    int radarAltFeet = MetersToFeet(state.alt_agl);
    int angels       = altFeet / 1000;

    std::ostringstream oss;

    int variant = responseCounter_++ % 3;
    switch (variant) {
    case 0:
        oss << "Altitude: " << altFeet << " feet";
        if (radarAltFeet > 0 && radarAltFeet < 5000)
            oss << ", radar " << radarAltFeet << " feet";
        oss << ".";
        break;
    case 1:
        oss << "We're at " << altFeet << " feet MSL";
        if (radarAltFeet > 0 && radarAltFeet < 5000)
            oss << ", " << radarAltFeet << " AGL";
        oss << ".";
        break;
    default:
        oss << "Angels " << angels << ", " << altFeet << " feet.";
        break;
    }

    return oss.str();
}

std::string InformationMode::QueryHeading() {
    auto state = dcs_->GetCurrentState();

    int heading = RadiansToDegrees(state.hdg_rad);

    std::ostringstream oss;
    oss << std::setfill('0');

    oss << Pick({
        "Heading: ",
        "We're on a ",
        "Course: "
    }) << std::setw(3) << heading;

    oss << Pick({
        " magnetic.",
        " degrees magnetic.",
        "."
    });

    return oss.str();
}

std::string InformationMode::QueryVerticalSpeed() {
    auto state = dcs_->GetCurrentState();

    int vsFpm = MetersPerSecToFeetPerMin(state.vs_ms);

    std::ostringstream oss;

    if (std::abs(vsFpm) < 100) {
        oss << Pick({
            "Vertical speed: level flight.",
            "Level. Vertical speed near zero.",
            "We're wings level, minimal vertical movement."
        });
    } else if (vsFpm > 0) {
        int variant = responseCounter_++ % 2;
        if (variant == 0)
            oss << "Climbing at " << vsFpm << " feet per minute.";
        else
            oss << "Vertical speed: plus " << vsFpm << " feet per minute. We're climbing.";
    } else {
        int variant = responseCounter_++ % 2;
        if (variant == 0)
            oss << "Descending at " << std::abs(vsFpm) << " feet per minute.";
        else
            oss << "Vertical speed: minus " << std::abs(vsFpm) << " feet per minute. We're descending.";
    }

    return oss.str();
}

std::string InformationMode::QueryGForce() {
    auto state = dcs_->GetCurrentState();

    float gNormal = state.gz;

    std::ostringstream oss;
    oss << std::fixed << std::setprecision(1);

    oss << Pick({
        "Pulling ",
        "G meter shows ",
        "We're at "
    }) << gNormal << " Gs.";

    if (gNormal > 7.0f) {
        oss << Pick({
            " Caution, high G.",
            " Watch it — high G loading.",
            " Ease off, high G."
        });
    }

    return oss.str();
}

std::string InformationMode::QueryEngines() {
    auto state = dcs_->GetCurrentState();

    std::ostringstream oss;

    if (state.rpm_left > 0 || state.rpm_right > 0) {
        int variant = responseCounter_++ % 2;
        if (variant == 0) {
            oss << "Engines: ";
            if (state.rpm_right > 0)
                oss << "right " << static_cast<int>(state.rpm_right) << " percent";
            if (state.rpm_left > 0 && state.rpm_right > 0)
                oss << ", ";
            if (state.rpm_left > 0)
                oss << "left " << static_cast<int>(state.rpm_left) << " percent";
            oss << ".";
        } else {
            oss << "Left engine at " << static_cast<int>(state.rpm_left)
                << " percent, right at " << static_cast<int>(state.rpm_right)
                << " percent.";
        }

        if (state.eng_l_failure || state.eng_r_failure) {
            oss << " Engine failure indicated.";
        }
    } else {
        oss << Pick({
            "Engines are shut down.",
            "Both engines offline.",
            "No engine RPM."
        });
    }

    return oss.str();
}

std::string InformationMode::QueryAircraft() {
    auto state = dcs_->GetCurrentState();

    std::ostringstream oss;

    if (state.aircraftType.empty()) {
        oss << "Aircraft type unknown.";
    } else {
        oss << Pick({
            "Flying the ",
            "We're in the ",
            "This is the "
        }) << state.aircraftType << ".";
    }

    return oss.str();
}

std::string InformationMode::QueryAoA() {
    auto state = dcs_->GetCurrentState();

    float aoaDeg = state.aoa_rad * 57.2958f;

    std::ostringstream oss;
    oss << std::fixed << std::setprecision(1);

    oss << Pick({
        "Angle of attack: ",
        "AoA showing ",
        "We're at "
    }) << aoaDeg << " degrees.";

    // F-4E on-speed AoA for landing is roughly 11-13 degrees (~17-19 units)
    if (aoaDeg > 20.0f) {
        oss << " High angle of attack — watch for departure.";
    } else if (aoaDeg > 13.0f && aoaDeg < 17.0f) {
        oss << " On-speed.";
    }

    return oss.str();
}

std::string InformationMode::QueryGear() {
    auto state = dcs_->GetCurrentState();

    std::ostringstream oss;

    if (state.gear_failure) {
        oss << "Gear system failure indicated.";
        return oss.str();
    }

    if (state.gear_value < 0.05f) {
        oss << Pick({
            "Gear up and locked.",
            "Gear retracted.",
            "Wheels up."
        });
    } else if (state.gear_value > 0.95f) {
        oss << Pick({
            "Gear down, three green.",
            "Gear down and locked.",
            "Three green, gear down."
        });
    } else {
        oss << "Gear in transit.";
    }

    return oss.str();
}

std::string InformationMode::QueryWarnings() {
    auto state = dcs_->GetCurrentState();

    std::vector<std::string> active;

    if (state.master_warning)  active.push_back("master warning");
    if (state.stall_warning)   active.push_back("stall warning");
    if (state.gear_failure)    active.push_back("gear failure");
    if (state.eng_l_failure)   active.push_back("left engine failure");
    if (state.eng_r_failure)   active.push_back("right engine failure");
    if (state.radar_failure)   active.push_back("radar failure");

    if (active.empty()) {
        return Pick({
            "No warnings. Clean board.",
            "Board is clean. No cautions.",
            "No active warnings."
        });
    }

    std::ostringstream oss;
    oss << "Warnings: ";
    for (std::size_t i = 0; i < active.size(); ++i) {
        if (i > 0) oss << ", ";
        oss << active[i];
    }
    oss << ".";
    return oss.str();
}

std::string InformationMode::QueryWeapons() {
    auto state = dcs_->GetCurrentState();

    std::ostringstream oss;

    int variant = responseCounter_++ % 2;
    if (variant == 0) {
        oss << "Guns: "  << state.cannon_rounds << " rounds. "
            << "Chaff: " << state.chaff_count   << ". "
            << "Flares: "<< state.flare_count   << ".";
    } else {
        oss << state.cannon_rounds << " gun rounds remaining. "
            << state.chaff_count   << " chaff, "
            << state.flare_count   << " flares.";
    }

    return oss.str();
}

std::string InformationMode::QueryWind() {
    auto state = dcs_->GetCurrentState();

    // Horizontal wind speed (world coords: X = east, Z = north in DCS)
    float horizontalMs  = std::sqrt(state.wind_x * state.wind_x +
                                    state.wind_z * state.wind_z);
    int   windKnots     = MetersPerSecToKnots(horizontalMs);

    // Wind-from direction (meteorological: direction wind is blowing FROM)
    // atan2(-east, -north) gives true heading of the source
    int windFromDeg = static_cast<int>(
        std::round(std::atan2(-state.wind_x, -state.wind_z) * 57.2958f));
    while (windFromDeg <   0) windFromDeg += 360;
    while (windFromDeg > 359) windFromDeg -= 360;

    std::ostringstream oss;
    oss << std::setfill('0');

    if (windKnots < 2) {
        oss << Pick({
            "Wind calm.",
            "Wind negligible.",
            "Winds light and variable."
        });
    } else {
        int variant = responseCounter_++ % 2;
        if (variant == 0) {
            oss << "Wind: " << std::setw(3) << windFromDeg
                << " at " << windKnots << " knots.";
        } else {
            oss << windKnots << " knots from " << std::setw(3) << windFromDeg << ".";
        }
    }

    return oss.str();
}

std::string InformationMode::QueryStatus() {
    auto state = dcs_->GetCurrentState();

    int altFeet  = MetersToFeet(state.alt_msl);
    int iasKnots = MetersPerSecToKnots(state.ias_ms);
    int heading  = RadiansToDegrees(state.hdg_rad);
    int fuelLbs  = KilogramsToPounds(state.fuel_int_kg + state.fuel_ext_kg);

    std::ostringstream oss;
    oss << std::setfill('0');

    int variant = responseCounter_++ % 2;
    if (variant == 0) {
        oss << "Status: "
            << altFeet  << " feet, "
            << iasKnots << " knots, "
            << "heading " << std::setw(3) << heading << ", "
            << fuelLbs  << " pounds fuel.";
    } else {
        oss << altFeet  << " feet, "
            << iasKnots << " knots, "
            << std::setw(3) << heading << " magnetic. "
            << fuelLbs  << " pounds of fuel remaining.";
    }

    // Append active warnings to status summary
    std::vector<std::string> active;
    if (state.master_warning) active.push_back("master warning");
    if (state.stall_warning)  active.push_back("stall");
    if (state.eng_l_failure)  active.push_back("left engine");
    if (state.eng_r_failure)  active.push_back("right engine");
    if (!active.empty()) {
        oss << " Warnings: ";
        for (std::size_t i = 0; i < active.size(); ++i) {
            if (i > 0) oss << ", ";
            oss << active[i];
        }
        oss << ".";
    }

    return oss.str();
}

// ============================================================================
//  Utility Conversions
// ============================================================================

int InformationMode::MetersToFeet(float meters) {
    return static_cast<int>(std::round(meters * 3.28084f));
}

int InformationMode::MetersPerSecToKnots(float ms) {
    return static_cast<int>(std::round(ms * 1.94384f));
}

int InformationMode::MetersPerSecToFeetPerMin(float ms) {
    return static_cast<int>(std::round(ms * 196.85f));
}

int InformationMode::RadiansToDegrees(float rad) {
    int deg = static_cast<int>(std::round(rad * 57.2958f));
    while (deg <   0) deg += 360;
    while (deg > 359) deg -= 360;
    return deg;
}

int InformationMode::KilogramsToPounds(float kg) {
    return static_cast<int>(std::round(kg * 2.20462f));
}

} // namespace disco
