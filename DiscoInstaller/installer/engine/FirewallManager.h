#pragma once

#include <string>

// ============================================================================
// FirewallManager - Add/remove Windows Firewall rules
// ============================================================================

class FirewallManager {
public:
    // Adds inbound + outbound allow rules for the Disco executable
    // Rule name: "Disco Flight Assistant"
    static bool AddApplicationRule(
        const std::wstring& exePath,
        const std::wstring& ruleName,
        const std::wstring& description
    );

    // Adds port-specific UDP rules for DCS communication
    // Inbound: UDP recvPort (DCS -> Disco)
    // Outbound: UDP sendPort (Disco -> DCS)
    static bool AddPortRules(
        unsigned short recvPort,   // UDP 7779 (DCS -> Disco)
        unsigned short sendPort,   // UDP 7780 (Disco -> DCS)
        const std::wstring& ruleNamePrefix,
        const std::wstring& description
    );

    // Removes rules by name
    static bool RemoveRule(const std::wstring& ruleName);

    // Removes port-specific rules by prefix
    static bool RemovePortRules(
        unsigned short recvPort,
        unsigned short sendPort,
        const std::wstring& ruleNamePrefix
    );

    static bool RuleExists(const std::wstring& ruleName);
};
