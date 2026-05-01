#pragma once

#include "aircraft/aircraft_module.h"

namespace disco {

/**
 * @brief F-14B Tomcat aircraft module
 *
 * Implements support for the Heatblur F-14B Tomcat including:
 * - Flight controls (gear, flaps, speed brake, hook, wing sweep)
 * - Weapons systems (AIM-54 Phoenix, AIM-7 Sparrow, AIM-9 Sidewinder, gun)
 * - RIO systems (radar, TWS, TCS)
 * - Carrier ops (hook, deck lock, wing fold)
 * - Checklists and sequences
 *
 * This module is a pure catalog and validator. It has no DCS dependency.
 * The caller (DirectControlMode) is responsible for sending commands to DCS.
 */
class F14Module : public AircraftModule {
public:
    F14Module();
    ~F14Module() override = default;

    // Identification
    std::string GetAircraftName() const override { return "F-14B Tomcat"; }
    std::string GetVariant()      const override { return "F-14B"; }
    std::string GetModuleId()     const override { return "f14b"; }

    // Controls
    const std::vector<ControlDefinition>& GetControls() const override { return controls_; }
    bool ValidateControl(const std::string& name, const std::string& position) override;
    bool HasControl(const std::string& name) const override;
    std::string GetDcsBiosId(const std::string& name) const override;

    // Weapons
    const std::vector<WeaponDefinition>& GetWeapons() const override { return weapons_; }
    bool SelectWeapon(const std::string& weapon) override;
    bool HasWeapon(const std::string& weapon) const override;

    // Procedures
    const std::vector<AircraftSequenceRef>&  GetSequences()  const override { return sequences_; }
    const std::vector<AircraftChecklistRef>& GetChecklists() const override { return checklists_; }

    // State
    void UpdateState(const DCSState& state) override;
    std::string GetStateInfo(const std::string& query) const override;

    // Patterns
    std::string GetPatternsPath() const override { return "data/patterns/f14_commands.json"; }

    // F-14B specific capabilities
    bool SupportsFeature(const std::string& feature) const override;

private:
    std::vector<ControlDefinition>     controls_;
    std::vector<WeaponDefinition>      weapons_;
    std::vector<AircraftSequenceRef>   sequences_;
    std::vector<AircraftChecklistRef>  checklists_;

    void InitializeControls();
    void InitializeWeapons();
    void InitializeSequences();
    void InitializeChecklists();

    ControlDefinition*       FindControl(const std::string& name);
    const ControlDefinition* FindControl(const std::string& name) const;
};

} // namespace disco
