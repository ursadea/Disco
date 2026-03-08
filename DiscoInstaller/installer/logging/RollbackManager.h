#pragma once

#include <functional>
#include <vector>
#include <mutex>

// Forward declaration
class InstallLogger;

// ============================================================================
// RollbackManager - Manages undo actions for installation rollback
// ============================================================================

class RollbackManager {
public:
    using RollbackAction = std::function<void()>;

    // Push an undo action. Actions are called in LIFO order on rollback.
    void Push(RollbackAction action);

    // Execute all undo actions in reverse order
    // Called by InstallEngine when a step returns false
    void Rollback(InstallLogger& logger);

    // Clear without executing (called on successful install)
    void Clear();

    bool HasActions() const;

private:
    std::vector<RollbackAction> m_actions;
    mutable std::mutex          m_mutex;  // mutable allows locking in const methods
};
