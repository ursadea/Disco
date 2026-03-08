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

    // Removes rules by name
    static bool RemoveRule(const std::wstring& ruleName);

    static bool RuleExists(const std::wstring& ruleName);
};
