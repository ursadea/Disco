#include "modes/mode_handler.h"
#include <iostream>

namespace jester {

ModeController::ModeController()
    : currentHandler_(nullptr) {
}

ModeController::~ModeController() = default;

void ModeController::RegisterMode(const std::string& modeName, 
                                  std::unique_ptr<ModeHandler> handler) {
    if (!handler) {
        std::cerr << "[ModeController] ERROR: Attempted to register null handler for mode: " 
                  << modeName << "\n";
        return;
    }

    modes_[modeName] = std::move(handler);

    // If this is the first mode, make it active
    if (currentMode_.empty()) {
        SwitchMode(modeName);
    }

    std::cout << "[ModeController] Registered mode: " << modeName << "\n";
}

bool ModeController::SwitchMode(const std::string& modeName) {
    auto it = modes_.find(modeName);
    if (it == modes_.end()) {
        std::cerr << "[ModeController] WARNING: Mode not found: " << modeName << "\n";
        return false;
    }

    // Call OnExit on current mode
    if (currentHandler_) {
        currentHandler_->OnExit();
    }

    // Switch to new mode
    currentMode_ = modeName;
    currentHandler_ = it->second.get();

    // Call OnEnter on new mode
    currentHandler_->OnEnter();

    std::cout << "[ModeController] Switched to mode: " << modeName << "\n";

    return true;
}

std::string ModeController::GetCurrentMode() const {
    return currentMode_;
}

ModeHandler* ModeController::GetCurrentHandler() const {
    return currentHandler_;
}

bool ModeController::HandleIntent(const Intent& intent) {
    if (!currentHandler_) {
        std::cerr << "[ModeController] WARNING: No active mode handler\n";
        return false;
    }

    return currentHandler_->HandleIntent(intent);
}

std::string ModeController::GenerateResponse(const Intent& intent) {
    if (!currentHandler_) {
        return "No active mode";
    }
    
    return currentHandler_->GenerateResponse(intent);
}

void ModeController::Update(float deltaTime) {
    if (currentHandler_) {
        currentHandler_->Update(deltaTime);
    }
}

std::vector<std::string> ModeController::GetAvailableModes() const {
    std::vector<std::string> modeNames;
    modeNames.reserve(modes_.size());
    
    for (const auto& [name, handler] : modes_) {
        modeNames.push_back(name);
    }
    
    return modeNames;
}

} // namespace jester
