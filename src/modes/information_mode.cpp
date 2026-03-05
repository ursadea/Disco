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
    queryHandlers_["fuel"] = [this]() { return QueryFuel(); };
    queryHandlers_["speed"] = [this]() { return QuerySpeed(); };
    queryHandlers_["airspeed"] = [this]() { return QuerySpeed(); };
    queryHandlers_["velocity"] = [this]() { return QuerySpeed(); };
    queryHandlers_["altitude"] = [this]() { return QueryAltitude(); };
    queryHandlers_["alt"] = [this]() { return QueryAltitude(); };
    queryHandlers_["heading"] = [this]() { return QueryHeading(); };
    queryHandlers_["vertical"] = [this]() { return QueryVerticalSpeed(); };
    queryHandlers_["climb"] = [this]() { return QueryVerticalSpeed(); };
    queryHandlers_["g"] = [this]() { return QueryGForce(); };
    queryHandlers_["gforce"] = [this]() { return QueryGForce(); };
    queryHandlers_["engines"] = [this]() { return QueryEngines(); };
    queryHandlers_["engine"] = [this]() { return QueryEngines(); };
    queryHandlers_["aircraft"] = [this]() { return QueryAircraft(); };
    queryHandlers_["status"] = [this]() { return QueryStatus(); };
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
// Query Handlers
// ============================================================================

std::string InformationMode::QueryFuel() {
    auto state = dcs_->GetCurrentState();
    
    int internalLbs = KilogramsToPounds(state.fuel_int_kg);
    int externalLbs = KilogramsToPounds(state.fuel_ext_kg);
    int totalLbs = internalLbs + externalLbs;
    
    std::ostringstream oss;
    
    if (externalLbs > 0) {
        oss << "Fuel: " << totalLbs << " pounds total. "
            << internalLbs << " internal, " << externalLbs << " external.";
    } else {
        oss << "Fuel: " << internalLbs << " pounds internal.";
    }
    
    // Warn if low
    if (totalLbs < 2000) {
        oss << " Fuel is low.";
    }
    
    return oss.str();
}

std::string InformationMode::QuerySpeed() {
    auto state = dcs_->GetCurrentState();
    
    int iasKnots = MetersPerSecToKnots(state.ias_ms);
    float mach = state.mach;
    
    std::ostringstream oss;
    oss << "Speed: " << iasKnots << " knots indicated, ";
    oss << std::fixed << std::setprecision(2) << "mach " << mach << ".";
    
    return oss.str();
}

std::string InformationMode::QueryAltitude() {
    auto state = dcs_->GetCurrentState();
    
    int altFeet = MetersToFeet(state.alt_msl);
    int radarAltFeet = MetersToFeet(state.alt_agl);
    
    std::ostringstream oss;
    oss << "Altitude: " << altFeet << " feet";
    
    // Add radar altitude if low
    if (radarAltFeet < 5000 && radarAltFeet > 0) {
        oss << ", radar " << radarAltFeet << " feet";
    }
    
    oss << ".";
    
    return oss.str();
}

std::string InformationMode::QueryHeading() {
    auto state = dcs_->GetCurrentState();
    
    int heading = RadiansToDegrees(state.hdg_rad);
    
    std::ostringstream oss;
    oss << "Heading: " << std::setfill('0') << std::setw(3) << heading << " magnetic.";
    
    return oss.str();
}

std::string InformationMode::QueryVerticalSpeed() {
    auto state = dcs_->GetCurrentState();
    
    int vsFeetPerMin = MetersPerSecToFeetPerMin(state.vs_ms);
    
    std::ostringstream oss;
    
    if (std::abs(vsFeetPerMin) < 100) {
        oss << "Vertical speed: level flight.";
    } else if (vsFeetPerMin > 0) {
        oss << "Climbing at " << vsFeetPerMin << " feet per minute.";
    } else {
        oss << "Descending at " << std::abs(vsFeetPerMin) << " feet per minute.";
    }
    
    return oss.str();
}

std::string InformationMode::QueryGForce() {
    auto state = dcs_->GetCurrentState();
    
    float gNormal = state.gz;  // Normal G (pull)
    
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(1);
    oss << "Pulling " << gNormal << " Gs.";
    
    if (gNormal > 7.0f) {
        oss << " Caution, high G.";
    }
    
    return oss.str();
}

std::string InformationMode::QueryEngines() {
    auto state = dcs_->GetCurrentState();
    
    std::ostringstream oss;
    
    if (state.rpm_left > 0 || state.rpm_right > 0) {
        oss << "Engines: ";
        
        if (state.rpm_right > 0) {
            oss << "right " << static_cast<int>(state.rpm_right) << " percent";
        }
        
        if (state.rpm_left > 0 && state.rpm_right > 0) {
            oss << ", ";
        }
        
        if (state.rpm_left > 0) {
            oss << "left " << static_cast<int>(state.rpm_left) << " percent";
        }
        
        oss << ".";
    } else {
        oss << "Engines are shut down.";
    }
    
    return oss.str();
}

std::string InformationMode::QueryAircraft() {
    auto state = dcs_->GetCurrentState();
    
    std::ostringstream oss;
    
    if (state.aircraftType.empty()) {
        oss << "Aircraft type unknown.";
    } else {
        oss << "Flying the " << state.aircraftType << ".";
    }
    
    return oss.str();
}

std::string InformationMode::QueryStatus() {
    auto state = dcs_->GetCurrentState();
    
    std::ostringstream oss;
    
    // Build comprehensive status
    int altFeet = MetersToFeet(state.alt_msl);
    int iasKnots = MetersPerSecToKnots(state.ias_ms);
    int heading = RadiansToDegrees(state.hdg_rad);
    int fuelLbs = KilogramsToPounds(state.fuel_int_kg + state.fuel_ext_kg);
    
    oss << "Status: ";
    oss << altFeet << " feet, ";
    oss << iasKnots << " knots, ";
    oss << "heading " << std::setfill('0') << std::setw(3) << heading << ", ";
    oss << fuelLbs << " pounds fuel.";
    
    return oss.str();
}

// ============================================================================
// Utility Conversions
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
    // Normalize to 0-359
    while (deg < 0) deg += 360;
    while (deg >= 360) deg -= 360;
    return deg;
}

int InformationMode::KilogramsToPounds(float kg) {
    return static_cast<int>(std::round(kg * 2.20462f));
}

} // namespace disco
