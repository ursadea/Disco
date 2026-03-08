#include "RollbackManager.h"
#include "InstallLogger.h"
#include <algorithm>

void RollbackManager::Push(RollbackAction action) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_actions.push_back(action);
}

void RollbackManager::Rollback(InstallLogger& logger) {
    std::lock_guard<std::mutex> lock(m_mutex);

    logger.Log(L"========================================");
    logger.Log(L"Rolling back installation...");
    logger.Log(L"Actions to undo: " + std::to_wstring(m_actions.size()));
    logger.Log(L"========================================");

    // Execute rollback actions in reverse order (LIFO - Last In, First Out)
    int actionCount = static_cast<int>(m_actions.size());
    int successCount = 0;
    int failureCount = 0;

    for (auto it = m_actions.rbegin(); it != m_actions.rend(); ++it) {
        try {
            (*it)(); // Execute the rollback action
            successCount++;
        } catch (const std::exception& ex) {
            failureCount++;
            logger.LogException(ex.what());
        } catch (...) {
            failureCount++;
            logger.LogError(L"Unknown exception during rollback action");
        }
    }

    logger.Log(L"========================================");
    logger.Log(L"Rollback complete:");
    logger.Log(L"  Total actions:  " + std::to_wstring(actionCount));
    logger.Log(L"  Successful:     " + std::to_wstring(successCount));
    logger.Log(L"  Failed:         " + std::to_wstring(failureCount));
    logger.Log(L"========================================");

    // Clear the rollback stack after execution
    m_actions.clear();
}

void RollbackManager::Clear() {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_actions.clear();
}

bool RollbackManager::HasActions() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return !m_actions.empty();
}
