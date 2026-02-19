#pragma once

#include "dcs/dcs_state.h"
#include <string>
#include <vector>
#include <map>
#include <memory>

namespace jester {

/**
 * @brief Defines a single aircraft control
 */
struct ControlDefinition {
    std::string name;              // Internal name (e.g., "GEAR")
    std::string dcsbiosId;         // DCS-BIOS control ID
    std::vector<std::string> validPositions;  // Valid positions/states
    std::string currentPosition;   // Current position (updated from DCS)
    std::string description;       // Human-readable description
};

/**
 * @brief Defines a weapon system
 */
struct WeaponDefinition {
    std::string name;              // Weapon name (e.g., "AIM-7 Sparrow")
    std::string type;              // "AAM", "AGM", "BOMB", "GUN", "ROCKET"
    std::vector<std::string> selectModes;  // DCS selection modes
    int quantity;                  // Current quantity
    int maxQuantity;               // Maximum capacity
};

/**
 * @brief Defines a checklist
 */
struct ChecklistDefinition {
    std::string name;              // Checklist name
    std::string jsonPath;          // Path to JSON definition
    std::string category;          // "normal", "emergency", "approach"
};

/**
 * @brief Defines a multi-step sequence
 */
struct SequenceDefinition {
    std::string name;              // Sequence name (e.g., "Cold Start")
    std::string jsonPath;          // Path to JSON definition
    std::string category;          // "startup", "shutdown", "config"
};

/**
 * @brief Base class for aircraft-specific modules
 * 
 * Each aircraft type (F-4E, F-14, etc.) implements this interface
 * to provide aircraft-specific controls, weapons, procedures, etc.
 */
class AircraftModule {
public:
    virtual ~AircraftModule() = default;
    
    // Identification
    virtual std::string GetAircraftName() const = 0;
    virtual std::string GetVariant() const = 0;
    virtual std::string GetModuleId() const = 0;  // e.g., "f4e", "f14b"
    
    // Controls
    virtual const std::vector<ControlDefinition>& GetControls() const = 0;
    virtual bool ExecuteControl(const std::string& name, const std::string& position) = 0;
    virtual bool HasControl(const std::string& name) const = 0;
    
    // Weapons
    virtual const std::vector<WeaponDefinition>& GetWeapons() const = 0;
    virtual bool SelectWeapon(const std::string& weapon) = 0;
    virtual bool HasWeapon(const std::string& weapon) const = 0;
    
    // Procedures
    virtual const std::vector<SequenceDefinition>& GetSequences() const = 0;
    virtual const std::vector<ChecklistDefinition>& GetChecklists() const = 0;
    
    // State
    virtual void UpdateState(const DCSState& state) = 0;
    virtual std::string GetStateInfo(const std::string& query) const = 0;
    
    // Patterns
    virtual std::string GetPatternsPath() const = 0;
    
    // Aircraft-specific capabilities
    virtual bool SupportsFeature(const std::string& feature) const {
        return false;
    }
    
protected:
    AircraftModule() = default;
};

/**
 * @brief Factory for creating aircraft modules
 */
class AircraftFactory {
public:
    /**
     * @brief Create an aircraft module for the given type
     * @param aircraftType Aircraft identifier (e.g., "F-4E", "f4e", "F-14B")
     * @return Unique pointer to aircraft module, or nullptr if not supported
     */
    static std::unique_ptr<AircraftModule> Create(const std::string& aircraftType);
    
    /**
     * @brief Get list of all supported aircraft
     */
    static std::vector<std::string> GetSupportedAircraft();
    
    /**
     * @brief Check if an aircraft type is supported
     */
    static bool IsSupported(const std::string& aircraftType);
};

} // namespace jester
