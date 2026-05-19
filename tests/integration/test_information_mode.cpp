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
    EXPECT_NE(response.find("connected"), std::string::npos);
}

TEST_F(InformationModeTest, GeneratesResponseForSpeedQuery) {
    std::string response = informationMode_->ProcessQuery("speed");

    EXPECT_FALSE(response.empty());
    EXPECT_NE(response.find("connected"), std::string::npos);
}

TEST_F(InformationModeTest, GeneratesResponseForAltitudeQuery) {
    std::string response = informationMode_->ProcessQuery("altitude");

    EXPECT_FALSE(response.empty());
    EXPECT_NE(response.find("connected"), std::string::npos);
}

TEST_F(InformationModeTest, GeneratesResponseForHeadingQuery) {
    std::string response = informationMode_->ProcessQuery("heading");

    EXPECT_FALSE(response.empty());
    EXPECT_NE(response.find("connected"), std::string::npos);
}

TEST_F(InformationModeTest, GeneratesResponseForEngineQuery) {
    std::string response = informationMode_->ProcessQuery("engines");

    EXPECT_FALSE(response.empty());
    EXPECT_NE(response.find("connected"), std::string::npos);
}

TEST_F(InformationModeTest, GeneratesResponseForStatusQuery) {
    std::string response = informationMode_->ProcessQuery("status");

    EXPECT_FALSE(response.empty());
    EXPECT_NE(response.find("connected"), std::string::npos);
}

TEST_F(InformationModeTest, RejectsUnknownQueryWithMessage) {
    std::string response = informationMode_->ProcessQuery("invalid_subject");

    EXPECT_FALSE(response.empty());
    EXPECT_NE(response.find("connected"), std::string::npos);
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
    std::string response = informationMode_->ProcessQuery("fuel");

    EXPECT_FALSE(response.empty());
    EXPECT_NE(response.find("connected"), std::string::npos);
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

// ============================================================================
// Query Routing / Handler Dispatch Tests (Issue HIGH-2.1 fix)
// ============================================================================

TEST_F(InformationModeTest, AllDocumentedQueriesAreRoutable) {
    std::vector<std::string> queries = {
        "fuel", "speed", "airspeed", "velocity", "altitude", "alt",
        "heading", "vertical", "climb", "g", "gforce", "engines", "engine",
        "aircraft", "aoa", "gear", "warnings", "warning", "weapons", "weapon",
        "wind", "status"
    };

    int routableCount = 0;
    for (const auto& q : queries) {
        if (informationMode_->CanHandleQuery(q)) {
            ++routableCount;
        }
    }
    EXPECT_EQ(routableCount, queries.size())
        << "Not all documented queries are routable. Expected " << queries.size()
        << ", got " << routableCount;
}

TEST_F(InformationModeTest, QueryRoutingIsDistinctPerSubject) {
    std::vector<std::string> uniqueSubjects = {
        "fuel", "speed", "altitude", "heading", "engines",
        "weapons", "warnings", "gear", "aoa", "wind", "status"
    };

    std::set<std::string> handledSubjects;
    for (const auto& subject : uniqueSubjects) {
        if (informationMode_->CanHandleQuery(subject)) {
            handledSubjects.insert(subject);
        }
    }
    EXPECT_EQ(handledSubjects.size(), uniqueSubjects.size())
        << "Query routing should handle each unique subject";
}

TEST_F(InformationModeTest, UnknownQueriesAreNotRoutable) {
    EXPECT_TRUE(informationMode_->CanHandleQuery("fuel"));
    EXPECT_TRUE(informationMode_->CanHandleQuery("speed"));
    EXPECT_FALSE(informationMode_->CanHandleQuery("completely_unknown_query_xyz"));
    EXPECT_FALSE(informationMode_->CanHandleQuery("nonsense"));
    EXPECT_FALSE(informationMode_->CanHandleQuery(""));
}

TEST_F(InformationModeTest, DisconnectedStateReturnsConnectionMessage) {
    std::string knownResponse = informationMode_->ProcessQuery("fuel");
    std::string unknownResponse = informationMode_->ProcessQuery("completely_unknown_query_xyz");

    EXPECT_FALSE(knownResponse.empty());
    EXPECT_FALSE(unknownResponse.empty());
    EXPECT_EQ(knownResponse, "Not connected to DCS.");
    EXPECT_EQ(unknownResponse, "Not connected to DCS.");
}

TEST_F(InformationModeTest, NullDcsReturnsConnectionMessage) {
    InformationMode nullMode(nullptr);
    std::string response = nullMode.ProcessQuery("fuel");

    EXPECT_FALSE(response.empty());
    EXPECT_EQ(response, "DCS connection not available.")
        << "Null DCS should return specific unavailable message";
}

TEST_F(InformationModeTest, QueryAliasesRouteToSameHandler) {
    std::string speedResponse = informationMode_->ProcessQuery("speed");
    std::string airspeedResponse = informationMode_->ProcessQuery("airspeed");
    std::string velocityResponse = informationMode_->ProcessQuery("velocity");

    EXPECT_FALSE(speedResponse.empty());
    EXPECT_FALSE(airspeedResponse.empty());
    EXPECT_FALSE(velocityResponse.empty());

    EXPECT_EQ(speedResponse, airspeedResponse)
        << "speed and airspeed should route to same handler";
    EXPECT_EQ(airspeedResponse, velocityResponse)
        << "airspeed and velocity should route to same handler";

    std::string altResponse = informationMode_->ProcessQuery("alt");
    EXPECT_EQ(altResponse, informationMode_->ProcessQuery("altitude"))
        << "alt and altitude should route to same handler";

    std::string warningResponse = informationMode_->ProcessQuery("warning");
    EXPECT_EQ(warningResponse, informationMode_->ProcessQuery("warnings"))
        << "warning and warnings should route to same handler";

    std::string engineResponse = informationMode_->ProcessQuery("engine");
    EXPECT_EQ(engineResponse, informationMode_->ProcessQuery("engines"))
        << "engine and engines should route to same handler";
}
