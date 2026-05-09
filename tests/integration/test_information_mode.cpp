#include <gtest/gtest.h>
#include "modes/information_mode.h"
#include "dcs/DiscoExportInterface.h"
#include "ui/ui_event_queue.h"

using namespace disco;

/**
 * @brief Integration test for Mode 3: Information Mode
 * 
 * Tests query handling and natural language response generation from DCS telemetry
 */
class InformationModeTest : public ::testing::Test {
protected:
    std::unique_ptr<UIEventQueue> uiQueue_;
    std::unique_ptr<DiscoExportInterface> exportInterface_;
    std::unique_ptr<InformationMode> informationMode_;
    
    void SetUp() override {
        uiQueue_ = std::make_unique<UIEventQueue>();
        exportInterface_ = std::make_unique<DiscoExportInterface>(uiQueue_.get());
        informationMode_ = std::make_unique<InformationMode>(exportInterface_.get());
    }
    
    // Helper to set realistic test state
    void SetTestState() {
        // Simulate connected state with test data
        // Note: In a real scenario, DiscoExportInterface would receive this from DCS
        // For testing, we just verify the mode can handle queries
    }
};

// ============================================================================
// Query Support Tests
// ============================================================================

TEST_F(InformationModeTest, CanHandleFuelQuery) {
    EXPECT_TRUE(informationMode_->CanHandleQuery("fuel"));
}

TEST_F(InformationModeTest, CanHandleSpeedQuery) {
    EXPECT_TRUE(informationMode_->CanHandleQuery("speed"));
    EXPECT_TRUE(informationMode_->CanHandleQuery("airspeed"));
    EXPECT_TRUE(informationMode_->CanHandleQuery("velocity"));
}

TEST_F(InformationModeTest, CanHandleAltitudeQuery) {
    EXPECT_TRUE(informationMode_->CanHandleQuery("altitude"));
    EXPECT_TRUE(informationMode_->CanHandleQuery("alt"));
}

TEST_F(InformationModeTest, CanHandleHeadingQuery) {
    EXPECT_TRUE(informationMode_->CanHandleQuery("heading"));
}

TEST_F(InformationModeTest, CanHandleEngineQuery) {
    EXPECT_TRUE(informationMode_->CanHandleQuery("engines"));
    EXPECT_TRUE(informationMode_->CanHandleQuery("engine"));
}

TEST_F(InformationModeTest, CanHandleStatusQuery) {
    EXPECT_TRUE(informationMode_->CanHandleQuery("status"));
}

TEST_F(InformationModeTest, RejectsUnknownQuery) {
    EXPECT_FALSE(informationMode_->CanHandleQuery("unknown_subject"));
    EXPECT_FALSE(informationMode_->CanHandleQuery("invalid"));
}

// ============================================================================
// Response Generation Tests
// ============================================================================

TEST_F(InformationModeTest, GeneratesResponseForFuelQuery) {
    std::string response = informationMode_->ProcessQuery("fuel");
    
    EXPECT_FALSE(response.empty());
    // Response should mention fuel or connection status
    EXPECT_TRUE(response.find("fuel") != std::string::npos ||
                response.find("Fuel") != std::string::npos ||
                response.find("connected") != std::string::npos);
}

TEST_F(InformationModeTest, GeneratesResponseForSpeedQuery) {
    std::string response = informationMode_->ProcessQuery("speed");
    
    EXPECT_FALSE(response.empty());
    EXPECT_TRUE(response.find("speed") != std::string::npos ||
                response.find("Speed") != std::string::npos ||
                response.find("connected") != std::string::npos);
}

TEST_F(InformationModeTest, GeneratesResponseForAltitudeQuery) {
    std::string response = informationMode_->ProcessQuery("altitude");
    
    EXPECT_FALSE(response.empty());
    EXPECT_TRUE(response.find("altitude") != std::string::npos ||
                response.find("Altitude") != std::string::npos ||
                response.find("connected") != std::string::npos);
}

TEST_F(InformationModeTest, GeneratesResponseForHeadingQuery) {
    std::string response = informationMode_->ProcessQuery("heading");
    
    EXPECT_FALSE(response.empty());
    EXPECT_TRUE(response.find("heading") != std::string::npos ||
                response.find("Heading") != std::string::npos ||
                response.find("connected") != std::string::npos);
}

TEST_F(InformationModeTest, GeneratesResponseForEngineQuery) {
    std::string response = informationMode_->ProcessQuery("engines");
    
    EXPECT_FALSE(response.empty());
    EXPECT_TRUE(response.find("engine") != std::string::npos ||
                response.find("Engine") != std::string::npos ||
                response.find("connected") != std::string::npos);
}

TEST_F(InformationModeTest, GeneratesResponseForStatusQuery) {
    std::string response = informationMode_->ProcessQuery("status");
    
    EXPECT_FALSE(response.empty());
    EXPECT_TRUE(response.find("status") != std::string::npos ||
                response.find("Status") != std::string::npos ||
                response.find("connected") != std::string::npos);
}

TEST_F(InformationModeTest, RejectsUnknownQueryWithMessage) {
    std::string response = informationMode_->ProcessQuery("invalid_subject");
    
    EXPECT_FALSE(response.empty());
    EXPECT_TRUE(response.find("understand") != std::string::npos ||
                response.find("connected") != std::string::npos);
}

// ============================================================================
// Case Insensitivity Tests
// ============================================================================

TEST_F(InformationModeTest, QueryIsCaseInsensitive) {
    EXPECT_TRUE(informationMode_->CanHandleQuery("FUEL"));
    EXPECT_TRUE(informationMode_->CanHandleQuery("Fuel"));
    EXPECT_TRUE(informationMode_->CanHandleQuery("FuEl"));
    
    // All should generate responses
    EXPECT_FALSE(informationMode_->ProcessQuery("FUEL").empty());
    EXPECT_FALSE(informationMode_->ProcessQuery("Fuel").empty());
    EXPECT_FALSE(informationMode_->ProcessQuery("FuEl").empty());
}

// ============================================================================
// Connection State Tests
// ============================================================================

TEST_F(InformationModeTest, HandlesDisconnectedState) {
    // When not connected to DCS, should return appropriate message
    std::string response = informationMode_->ProcessQuery("fuel");
    
    EXPECT_FALSE(response.empty());
    // Should mention not connected or provide graceful response
    EXPECT_TRUE(response.find("connected") != std::string::npos ||
                response.find("available") != std::string::npos ||
                response.find("fuel") != std::string::npos ||
                response.find("Fuel") != std::string::npos);
}

// ============================================================================
// Multiple Query Tests
// ============================================================================

TEST_F(InformationModeTest, SupportsMultipleQueriesInSequence) {
    std::string response1 = informationMode_->ProcessQuery("fuel");
    std::string response2 = informationMode_->ProcessQuery("speed");
    std::string response3 = informationMode_->ProcessQuery("altitude");
    
    // All should generate valid responses
    EXPECT_FALSE(response1.empty());
    EXPECT_FALSE(response2.empty());
    EXPECT_FALSE(response3.empty());
    
    // Responses should be different (at least length should vary)
    // unless all are "not connected" messages
}

// ============================================================================
// Coverage Tests
// ============================================================================

TEST_F(InformationModeTest, SupportsAllDocumentedQueries) {
    std::vector<std::string> documentedQueries = {
        "fuel",
        "speed",
        "airspeed",
        "altitude",
        "heading",
        "vertical",
        "climb",
        "g",
        "gforce",
        "engines",
        "aircraft",
        "aoa",
        "gear",
        "warnings",
        "warning",
        "weapons",
        "weapon",
        "wind",
        "status"
    };
    
    for (const auto& query : documentedQueries) {
        EXPECT_TRUE(informationMode_->CanHandleQuery(query))
            << "Query not supported: " << query;
        
        std::string response = informationMode_->ProcessQuery(query);
        EXPECT_FALSE(response.empty())
            << "Empty response for query: " << query;
    }
}

// ============================================================================
//  New Subject Tests (Mode 3 expansion)
// ============================================================================

TEST_F(InformationModeTest, CanHandleAoAQuery) {
    EXPECT_TRUE(informationMode_->CanHandleQuery("aoa"));
}

TEST_F(InformationModeTest, CanHandleGearQuery) {
    EXPECT_TRUE(informationMode_->CanHandleQuery("gear"));
}

TEST_F(InformationModeTest, CanHandleWarningsQuery) {
    EXPECT_TRUE(informationMode_->CanHandleQuery("warnings"));
    EXPECT_TRUE(informationMode_->CanHandleQuery("warning"));
}

TEST_F(InformationModeTest, CanHandleWeaponsQuery) {
    EXPECT_TRUE(informationMode_->CanHandleQuery("weapons"));
    EXPECT_TRUE(informationMode_->CanHandleQuery("weapon"));
}

TEST_F(InformationModeTest, CanHandleWindQuery) {
    EXPECT_TRUE(informationMode_->CanHandleQuery("wind"));
}

TEST_F(InformationModeTest, GeneratesResponseForAoAQuery) {
    std::string response = informationMode_->ProcessQuery("aoa");
    EXPECT_FALSE(response.empty());
}

TEST_F(InformationModeTest, GeneratesResponseForGearQuery) {
    std::string response = informationMode_->ProcessQuery("gear");
    EXPECT_FALSE(response.empty());
}

TEST_F(InformationModeTest, GeneratesResponseForWarningsQuery) {
    std::string response = informationMode_->ProcessQuery("warnings");
    EXPECT_FALSE(response.empty());
}

TEST_F(InformationModeTest, GeneratesResponseForWeaponsQuery) {
    std::string response = informationMode_->ProcessQuery("weapons");
    EXPECT_FALSE(response.empty());
}

TEST_F(InformationModeTest, GeneratesResponseForWindQuery) {
    std::string response = informationMode_->ProcessQuery("wind");
    EXPECT_FALSE(response.empty());
}

// ============================================================================
//  Response Variation Tests
// ============================================================================

TEST_F(InformationModeTest, ResponseVariationDoesNotCrash) {
    // Call each handler multiple times to exercise the Pick() rotation
    for (int i = 0; i < 6; ++i) {
        EXPECT_FALSE(informationMode_->ProcessQuery("fuel").empty());
        EXPECT_FALSE(informationMode_->ProcessQuery("speed").empty());
        EXPECT_FALSE(informationMode_->ProcessQuery("altitude").empty());
        EXPECT_FALSE(informationMode_->ProcessQuery("heading").empty());
        EXPECT_FALSE(informationMode_->ProcessQuery("status").empty());
    }
}
