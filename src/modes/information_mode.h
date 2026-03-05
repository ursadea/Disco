#pragma once
#include "dcs/DiscoExportInterface.h"
#include <string>
#include <functional>
#include <map>

namespace disco {

/**
 * @brief Information Mode Query Handler
 * 
 * Converts user queries about aircraft state into natural language responses
 * using live telemetry data from DiscoExportInterface.
 * 
 * Supported Queries:
 * - Fuel state
 * - Airspeed (IAS, TAS, Mach)
 * - Altitude (MSL, AGL)
 * - Heading
 * - Vertical speed
 * - G-loading
 * - Engine status
 * - Aircraft type
 */
class InformationMode {
public:
    explicit InformationMode(DiscoExportInterface* exportInterface);
    ~InformationMode() = default;
    
    /**
     * @brief Process a state query and generate a natural language response
     * 
     * @param subject The query subject (e.g., "fuel", "speed", "altitude")
     * @return Natural language response string
     */
    std::string ProcessQuery(const std::string& subject);
    
    /**
     * @brief Check if a query subject is supported
     */
    bool CanHandleQuery(const std::string& subject) const;
    
private:
    DiscoExportInterface* dcs_;
    
    // Query handlers for different subjects
    std::string QueryFuel();
    std::string QuerySpeed();
    std::string QueryAltitude();
    std::string QueryHeading();
    std::string QueryVerticalSpeed();
    std::string QueryGForce();
    std::string QueryEngines();
    std::string QueryAircraft();
    std::string QueryStatus();  // Comprehensive status report
    
    // Utility conversions
    static int MetersToFeet(float meters);
    static int MetersPerSecToKnots(float ms);
    static int MetersPerSecToFeetPerMin(float ms);
    static int RadiansToDegrees(float rad);
    static int KilogramsToPounds(float kg);
    
    // Map of query subjects to handlers
    using QueryHandler = std::function<std::string()>;
    std::map<std::string, QueryHandler> queryHandlers_;
    
    void InitializeHandlers();
};

} // namespace disco
