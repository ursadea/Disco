#include "aircraft/aircraft_module.h"
#include "aircraft/f4e_module.h"
#include <algorithm>
#include <cctype>

namespace jester {

std::unique_ptr<AircraftModule> AircraftFactory::Create(const std::string& aircraftType) {
    // Normalize to lowercase for comparison
    std::string type = aircraftType;
    std::transform(type.begin(), type.end(), type.begin(),
                  [](unsigned char c) { return std::tolower(c); });
    
    // Remove hyphens and spaces
    type.erase(std::remove(type.begin(), type.end(), '-'), type.end());
    type.erase(std::remove(type.begin(), type.end(), ' '), type.end());
    
    // F-4E Phantom II
    if (type == "f4e" || type == "f4" || type == "phantom" || type == "phantomii") {
        return std::make_unique<F4EModule>();
    }
    
    // Add more aircraft here as they're implemented
    // if (type == "f14" || type == "f14b" || type == "tomcat") {
    //     return std::make_unique<F14Module>();
    // }
    
    return nullptr;
}

std::vector<std::string> AircraftFactory::GetSupportedAircraft() {
    return {
        "F-4E Phantom II"
        // Add more as implemented
        // "F-14B Tomcat"
    };
}

bool AircraftFactory::IsSupported(const std::string& aircraftType) {
    return Create(aircraftType) != nullptr;
}

} // namespace jester
