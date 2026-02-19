#pragma once

#include "aircraft/aircraft_module.h"
#include "dcs/dcs_manager.h"

namespace jester {

/**
 * @brief F-4E Phantom II aircraft module
 * 
 * Implements support for the F-4E Phantom II including:
 * - Flight controls (gear, flaps, speed brake, hook)
 * - Weapons systems (AIM-7, AIM-9, AGM-65, bombs, gun)
 * - Radar and avionics
 * - Checklists and startup procedures
 */
class F4EModule : public AircraftModule {
public:
    explicit F4EModule(DCSManager* dcsManager = nullptr);
    ~F4EModule() override = default;
    
    // Identification
    std::string GetAircraftName() const override { return "F-4E Phantom II"; }
    std::string GetVariant() const override { return "F-4E"; }
    std::string GetModuleId() const override { return "f4e"; }
    
    // Controls
    const std::vector<ControlDefinition>& GetControls() const override { return controls_; }
    bool ExecuteControl(const std::string& name, const std::string& position) override;
    bool HasControl(const std::string& name) const override;
    
    // Weapons
    const std::vector<WeaponDefinition>& GetWeapons() const override { return weapons_; }
    bool SelectWeapon(const std::string& weapon) override;
    bool HasWeapon(const std::string& weapon) const override;
    
    // Procedures
    const std::vector<SequenceDefinition>& GetSequences() const override { return sequences_; }
    const std::vector<ChecklistDefinition>& GetChecklists() const override { return checklists_; }
    
    // State
    void UpdateState(const DCSState& state) override;
    std::string GetStateInfo(const std::string& query) const override;
    
    // Patterns
    std::string GetPatternsPath() const override { return "data/patterns/f4e_commands.json"; }
    
    // F-4E specific capabilities
    bool SupportsFeature(const std::string& feature) const override;
    
private:
    DCSManager* dcs_;

    std::vector<ControlDefinition> controls_;
    std::vector<WeaponDefinition> weapons_;
    std::vector<SequenceDefinition> sequences_;
    std::vector<ChecklistDefinition> checklists_;

    void InitializeControls();
    void InitializeWeapons();
    void InitializeSequences();
    void InitializeChecklists();

    // Helper to find control by name
    ControlDefinition* FindControl(const std::string& name);
    const ControlDefinition* FindControl(const std::string& name) const;
};

} // namespace jester
