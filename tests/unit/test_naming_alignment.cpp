#include <gtest/gtest.h>
#include <nlohmann/json.hpp>
#include <fstream>
#include <filesystem>
#include <set>
#include "aircraft/f4e_module.h"
#include "dcs/DiscoCommandTable.h"

using json = nlohmann::json;
using namespace disco;
namespace fs = std::filesystem;

/**
 * @brief Test fixture for naming alignment validation
 * 
 * Validates that intent control IDs, aircraft module dcsbiosIds,
 * and command table action names are properly aligned according to
 * the Naming Convention Specification.
 */
class NamingAlignmentTest : public ::testing::Test {
protected:
    std::unique_ptr<F4EModule> f4e_;
    json intentData_;
    json commandTableData_;
    
    void SetUp() override {
        // Create F-4E aircraft module
        f4e_ = std::make_unique<F4EModule>();
        
        // Load intent definitions
        LoadIntentFile("data/intents/f4e_intents.json");
        
        // Load command table
        LoadCommandTable("data/F4E_CommandTable.json");
    }
    
    void LoadIntentFile(const std::string& path) {
        fs::path intentPath = FindDataFile(path);
        if (!fs::exists(intentPath)) {
            GTEST_SKIP() << "Intent file not found: " << intentPath;
        }
        
        std::ifstream file(intentPath);
        if (!file.is_open()) {
            FAIL() << "Failed to open intent file: " << intentPath;
        }
        
        file >> intentData_;
    }
    
    void LoadCommandTable(const std::string& path) {
        fs::path tablePath = FindDataFile(path);
        if (!fs::exists(tablePath)) {
            GTEST_SKIP() << "Command table not found: " << tablePath;
        }
        
        std::ifstream file(tablePath);
        if (!file.is_open()) {
            FAIL() << "Failed to open command table: " << tablePath;
        }
        
        file >> commandTableData_;
    }
    
    // Walk up from current directory to find data/ directory
    fs::path FindDataFile(const std::string& relativePath) {
        fs::path current = fs::current_path();
        for (int i = 0; i < 8; ++i) {
            fs::path candidate = current / relativePath;
            if (fs::exists(candidate)) {
                return candidate;
            }
            if (!current.has_parent_path()) break;
            current = current.parent_path();
        }
        return relativePath;
    }
    
    // Extract control ID from intent
    std::string GetIntentControl(const json& intent) {
        if (intent.contains("control") && intent["control"].is_string()) {
            return intent["control"].get<std::string>();
        }
        return "";
    }
    
    // Extract value from intent
    std::string GetIntentValue(const json& intent) {
        if (intent.contains("value") && intent["value"].is_string()) {
            return intent["value"].get<std::string>();
        }
        return "";
    }
};

// ============================================================================
// Layer 1 → Layer 2 Validation: Intent Control IDs match Aircraft dcsbiosIds
// ============================================================================

TEST_F(NamingAlignmentTest, IntentControlIDsMatchAircraftDcsBiosIds) {
    ASSERT_TRUE(intentData_.contains("intents")) 
        << "Intent file missing 'intents' array";
    
    auto controls = f4e_->GetControls();
    ASSERT_GT(controls.size(), 0) 
        << "F4EModule has no controls defined";
    
    // Build map of dcsbiosId -> control for quick lookup
    std::map<std::string, ControlDefinition> dcsbiosMap;
    for (const auto& ctrl : controls) {
        dcsbiosMap[ctrl.dcsbiosId] = ctrl;
    }
    
    int validatedCount = 0;
    for (const auto& intent : intentData_["intents"]) {
        if (intent["type"] != "DirectControl") continue;
        
        std::string controlId = GetIntentControl(intent);
        if (controlId.empty()) continue;
        
        EXPECT_TRUE(dcsbiosMap.count(controlId) > 0)
            << "Intent control '" << controlId 
            << "' (intent: " << intent["name"] << ") "
            << "not found in aircraft module dcsbiosIds";
        
        validatedCount++;
    }
    
    EXPECT_GT(validatedCount, 0) 
        << "No DirectControl intents found to validate";
}

// ============================================================================
// Layer 1 → Layer 2 Validation: Intent Values match Aircraft validPositions
// ============================================================================

TEST_F(NamingAlignmentTest, IntentValuesMatchAircraftValidPositions) {
    ASSERT_TRUE(intentData_.contains("intents"));
    
    auto controls = f4e_->GetControls();
    std::map<std::string, ControlDefinition> dcsbiosMap;
    for (const auto& ctrl : controls) {
        dcsbiosMap[ctrl.dcsbiosId] = ctrl;
    }
    
    int validatedCount = 0;
    for (const auto& intent : intentData_["intents"]) {
        if (intent["type"] != "DirectControl") continue;
        
        std::string controlId = GetIntentControl(intent);
        std::string value = GetIntentValue(intent);
        
        if (controlId.empty() || value.empty()) continue;
        
        auto it = dcsbiosMap.find(controlId);
        if (it == dcsbiosMap.end()) continue;  // Already caught by previous test
        
        const auto& validPositions = it->second.validPositions;
        bool found = std::find(validPositions.begin(), validPositions.end(), value) 
                     != validPositions.end();
        
        EXPECT_TRUE(found)
            << "Intent value '" << value 
            << "' for control '" << controlId 
            << "' (intent: " << intent["name"] << ") "
            << "not found in aircraft module validPositions";
        
        validatedCount++;
    }
    
    EXPECT_GT(validatedCount, 0);
}

// ============================================================================
// Naming Convention: All dcsbiosIds use UPPERCASE_WITH_UNDERSCORES
// ============================================================================

TEST_F(NamingAlignmentTest, AircraftDcsBiosIdsUseProperCase) {
    auto controls = f4e_->GetControls();
    
    for (const auto& ctrl : controls) {
        // Check that dcsbiosId contains only uppercase letters, digits, underscores
        for (char c : ctrl.dcsbiosId) {
            EXPECT_TRUE(std::isupper(c) || std::isdigit(c) || c == '_')
                << "dcsbiosId '" << ctrl.dcsbiosId 
                << "' contains invalid character '" << c 
                << "' (must be UPPERCASE_WITH_UNDERSCORES)";
        }
        
        // Check that it doesn't start or end with underscore
        EXPECT_NE(ctrl.dcsbiosId.front(), '_')
            << "dcsbiosId '" << ctrl.dcsbiosId << "' starts with underscore";
        EXPECT_NE(ctrl.dcsbiosId.back(), '_')
            << "dcsbiosId '" << ctrl.dcsbiosId << "' ends with underscore";
    }
}

TEST_F(NamingAlignmentTest, AircraftValidPositionsUseProperCase) {
    auto controls = f4e_->GetControls();
    
    for (const auto& ctrl : controls) {
        for (const auto& pos : ctrl.validPositions) {
            // Check that position uses only uppercase letters, digits, underscores
            for (char c : pos) {
                EXPECT_TRUE(std::isupper(c) || std::isdigit(c) || c == '_')
                    << "Position '" << pos 
                    << "' in control '" << ctrl.dcsbiosId 
                    << "' contains invalid character '" << c 
                    << "' (must be UPPERCASE_WITH_UNDERSCORES)";
            }
        }
    }
}

// ============================================================================
// Command Table Validation: Action names follow {CONTROL}_{POSITION} pattern
// ============================================================================

TEST_F(NamingAlignmentTest, CommandTableActionsFollowNamingPattern) {
    ASSERT_TRUE(commandTableData_.contains("actions"))
        << "Command table missing 'actions' object";
    
    const auto& actions = commandTableData_["actions"];
    
    for (auto it = actions.begin(); it != actions.end(); ++it) {
        std::string actionName = it.key();
        
        // Skip comment entries
        if (actionName.starts_with("_note_") || actionName.starts_with("_comment_")) {
            continue;
        }
        
        // Check UPPERCASE_WITH_UNDERSCORES
        for (char c : actionName) {
            EXPECT_TRUE(std::isupper(c) || std::isdigit(c) || c == '_')
                << "Action name '" << actionName 
                << "' contains invalid character '" << c 
                << "' (must be UPPERCASE_WITH_UNDERSCORES)";
        }
        
        // Action should contain at least one underscore (CONTROL_POSITION pattern)
        EXPECT_NE(actionName.find('_'), std::string::npos)
            << "Action name '" << actionName 
            << "' doesn't follow CONTROL_POSITION pattern (no underscore)";
    }
}

// ============================================================================
// Consistency: All layers use the same control identifiers
// ============================================================================

TEST_F(NamingAlignmentTest, ThreeLayerConsistency) {
    ASSERT_TRUE(intentData_.contains("intents"));
    
    auto controls = f4e_->GetControls();
    std::set<std::string> aircraftControls;
    for (const auto& ctrl : controls) {
        aircraftControls.insert(ctrl.dcsbiosId);
    }
    
    // Collect all intent control references
    std::set<std::string> intentControls;
    for (const auto& intent : intentData_["intents"]) {
        if (intent["type"] != "DirectControl") continue;
        
        std::string controlId = GetIntentControl(intent);
        if (!controlId.empty()) {
            intentControls.insert(controlId);
        }
    }
    
    // Verify each intent control exists in aircraft module
    for (const auto& intentCtrl : intentControls) {
        EXPECT_TRUE(aircraftControls.count(intentCtrl) > 0)
            << "Intent references control '" << intentCtrl 
            << "' not defined in aircraft module";
    }
}

// ============================================================================
// Regression Tests: Known Working Controls
// ============================================================================

TEST_F(NamingAlignmentTest, KnownControlsAreAligned) {
    // These are known controls that MUST be properly aligned
    struct KnownControl {
        std::string intentControl;
        std::string aircraftDcsBiosId;
        std::string position;
    };
    
    std::vector<KnownControl> knownControls = {
        {"GEAR_LEVER", "GEAR_LEVER", "DOWN"},
        {"GEAR_LEVER", "GEAR_LEVER", "UP"},
        {"FLAP_SWITCH", "FLAP_SWITCH", "FULL"},
        {"FLAP_SWITCH", "FLAP_SWITCH", "HALF"},
        {"FLAP_SWITCH", "FLAP_SWITCH", "UP"},
        {"SPEED_BRAKE_SWITCH", "SPEED_BRAKE_SWITCH", "OUT"},
        {"SPEED_BRAKE_SWITCH", "SPEED_BRAKE_SWITCH", "IN"},
    };
    
    auto controls = f4e_->GetControls();
    std::map<std::string, ControlDefinition> dcsbiosMap;
    for (const auto& ctrl : controls) {
        dcsbiosMap[ctrl.dcsbiosId] = ctrl;
    }
    
    for (const auto& known : knownControls) {
        // Verify control exists
        ASSERT_TRUE(dcsbiosMap.count(known.aircraftDcsBiosId) > 0)
            << "Known control '" << known.aircraftDcsBiosId << "' not found";
        
        // Verify position is valid
        const auto& ctrl = dcsbiosMap[known.aircraftDcsBiosId];
        bool hasPosition = std::find(ctrl.validPositions.begin(), 
                                     ctrl.validPositions.end(), 
                                     known.position) != ctrl.validPositions.end();
        
        EXPECT_TRUE(hasPosition)
            << "Known control '" << known.aircraftDcsBiosId 
            << "' missing position '" << known.position << "'";
    }
}

// ============================================================================
// Documentation: Verify test data files exist
// ============================================================================

TEST_F(NamingAlignmentTest, RequiredDataFilesExist) {
    std::vector<std::string> requiredFiles = {
        "data/intents/f4e_intents.json",
        "data/F4E_CommandTable.json"
    };
    
    for (const auto& file : requiredFiles) {
        fs::path filePath = FindDataFile(file);
        EXPECT_TRUE(fs::exists(filePath))
            << "Required data file not found: " << file;
    }
}
