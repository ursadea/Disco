#include "sequences/checklist_manager.h"
#include <iostream>
#include <filesystem>
#include <algorithm>

namespace fs = std::filesystem;

namespace disco {

ChecklistManager::ChecklistManager() = default;

bool ChecklistManager::LoadChecklists(const std::string& data_dir) {
    if (!fs::exists(data_dir) || !fs::is_directory(data_dir)) {
        std::cerr << "[ChecklistManager] Directory not found: " << data_dir << "\n";
        return false;
    }
    
    int loaded_count = 0;
    
    for (const auto& entry : fs::directory_iterator(data_dir)) {
        if (entry.path().extension() == ".json") {
            if (LoadChecklist(entry.path().string())) {
                loaded_count++;
            }
        }
    }
    
    std::cout << "[ChecklistManager] Loaded " << loaded_count << " checklists from " << data_dir << "\n";
    return loaded_count > 0;
}

bool ChecklistManager::LoadChecklist(const std::string& filepath) {
    auto checklists = Checklist::LoadFromFile(filepath);
    
    for (const auto& cl : checklists) {
        if (cl.id.empty()) {
            std::cerr << "[ChecklistManager] Skipping checklist with empty ID from " << filepath << "\n";
            continue;
        }
        
        checklists_[cl.id] = cl;
        std::cout << "[ChecklistManager] Loaded checklist: " << cl.display_name 
                  << " (ID: " << cl.id << ", " << cl.items.size() << " items)\n";
    }
    
    return !checklists.empty();
}

bool ChecklistManager::StartChecklist(const std::string& checklist_id) {
    std::lock_guard<std::mutex> lock(state_mutex_);
    
    if (IsRunning()) {
        std::cerr << "[ChecklistManager] A checklist is already running\n";
        return false;
    }
    
    auto it = checklists_.find(checklist_id);
    if (it == checklists_.end()) {
        std::cerr << "[ChecklistManager] Checklist not found: " << checklist_id << "\n";
        return false;
    }
    
    current_checklist_ = &it->second;
    current_item_index_ = 0;
    repeat_count_ = 0;
    state_ = ChecklistState::CHALLENGE_PLAYED;
    
    std::cout << "[ChecklistManager] Starting checklist: " << current_checklist_->display_name << "\n";
    
    // Speak first challenge
    SpeakChallenge();
    
    if (status_callback_) {
        status_callback_(state_, current_item_index_);
    }
    
    return true;
}

bool ChecklistManager::StartChecklistByPhrase(const std::string& trigger_phrase) {
    // Normalize the phrase (lowercase)
    std::string normalized = trigger_phrase;
    std::transform(normalized.begin(), normalized.end(), normalized.begin(), ::tolower);
    
    // Find matching checklist
    for (const auto& [id, cl] : checklists_) {
        std::string cl_phrase = cl.trigger_phrase;
        std::transform(cl_phrase.begin(), cl_phrase.end(), cl_phrase.begin(), ::tolower);
        
        if (cl_phrase.find(normalized) != std::string::npos ||
            normalized.find(cl_phrase) != std::string::npos) {
            return StartChecklist(id);
        }
    }
    
    return false;
}

bool ChecklistManager::ProcessResponse(const std::string& response) {
    std::lock_guard<std::mutex> lock(state_mutex_);
    
    if (state_ != ChecklistState::LISTENING_FOR_ANSWER) {
        return false;
    }
    
    if (!current_checklist_ || current_item_index_ >= current_checklist_->items.size()) {
        return false;
    }
    
    // Check if response is valid
    if (IsValidResponse(response)) {
        const auto& item = current_checklist_->items[current_item_index_];
        
        // Speak confirmation
        if (tts_callback_ && !item.confirmation.empty()) {
            tts_callback_(item.confirmation);
        }
        
        std::cout << "[ChecklistManager] Valid response: " << response << "\n";
        
        state_ = ChecklistState::ITEM_COMPLETE;
        AdvanceToNextItem();
        
        return true;
    }
    
    return false;
}

void ChecklistManager::Abort() {
    std::lock_guard<std::mutex> lock(state_mutex_);
    
    if (!IsRunning()) {
        return;
    }
    
    std::cout << "[ChecklistManager] Checklist aborted\n";
    
    if (tts_callback_) {
        tts_callback_("Checklist aborted.");
    }
    
    state_ = ChecklistState::ABORTED;
    current_checklist_ = nullptr;
    current_item_index_ = 0;
    
    if (status_callback_) {
        status_callback_(state_, current_item_index_);
    }
}

void ChecklistManager::Tick() {
    std::lock_guard<std::mutex> lock(state_mutex_);
    
    if (state_ != ChecklistState::LISTENING_FOR_ANSWER) {
        return;
    }
    
    if (!current_checklist_ || current_item_index_ >= current_checklist_->items.size()) {
        return;
    }
    
    const auto& item = current_checklist_->items[current_item_index_];
    
    auto now = std::chrono::steady_clock::now();
    auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(now - challenge_time_).count();
    
    if (elapsed > item.timeout_sec) {
        repeat_count_++;
        
        if (repeat_count_ == 1) {
            // First timeout - repeat with "say again"
            if (tts_callback_) {
                tts_callback_("Say again, " + item.challenge);
            }
            std::cout << "[ChecklistManager] Timeout - repeating challenge\n";
        }
        else if (repeat_count_ >= 2) {
            // Second timeout - pause and ask to continue or abort
            if (tts_callback_) {
                tts_callback_("Checklist paused. Continue or abort?");
            }
            std::cout << "[ChecklistManager] Multiple timeouts - pausing checklist\n";
            state_ = ChecklistState::CHALLENGE_PLAYED;  // Wait for continue/abort command
        }
        
        challenge_time_ = now;  // Reset timer
    }
}

std::string ChecklistManager::GetCurrentChecklistName() const {
    std::lock_guard<std::mutex> lock(state_mutex_);
    return current_checklist_ ? current_checklist_->display_name : "";
}

int ChecklistManager::GetTotalItemCount() const {
    std::lock_guard<std::mutex> lock(state_mutex_);
    return current_checklist_ ? static_cast<int>(current_checklist_->items.size()) : 0;
}

std::string ChecklistManager::GetCurrentChallenge() const {
    std::lock_guard<std::mutex> lock(state_mutex_);
    
    if (!current_checklist_ || current_item_index_ >= current_checklist_->items.size()) {
        return "";
    }
    
    return current_checklist_->items[current_item_index_].challenge;
}

std::vector<std::string> ChecklistManager::GetLoadedChecklistIds() const {
    std::vector<std::string> ids;
    ids.reserve(checklists_.size());
    
    for (const auto& [id, cl] : checklists_) {
        ids.push_back(id);
    }
    
    return ids;
}

void ChecklistManager::AdvanceToNextItem() {
    current_item_index_++;
    repeat_count_ = 0;
    
    if (current_item_index_ >= current_checklist_->items.size()) {
        // Checklist complete
        std::cout << "[ChecklistManager] Checklist complete: " << current_checklist_->display_name << "\n";
        
        if (tts_callback_) {
            tts_callback_("Checklist complete.");
        }
        
        state_ = ChecklistState::COMPLETE;
        current_checklist_ = nullptr;
        current_item_index_ = 0;
    } else {
        // Move to next item
        state_ = ChecklistState::CHALLENGE_PLAYED;
        SpeakChallenge();
    }
    
    if (status_callback_) {
        status_callback_(state_, current_item_index_);
    }
}

void ChecklistManager::SpeakChallenge() {
    if (!current_checklist_ || current_item_index_ >= current_checklist_->items.size()) {
        return;
    }
    
    const auto& item = current_checklist_->items[current_item_index_];
    
    if (tts_callback_) {
        tts_callback_(item.challenge);
    }
    
    challenge_time_ = std::chrono::steady_clock::now();
    state_ = ChecklistState::LISTENING_FOR_ANSWER;
    
    std::cout << "[ChecklistManager] Challenge " << (current_item_index_ + 1) << "/" 
              << current_checklist_->items.size() << ": " << item.challenge << "\n";
}

bool ChecklistManager::IsValidResponse(const std::string& response) const {
    if (!current_checklist_ || current_item_index_ >= current_checklist_->items.size()) {
        return false;
    }
    
    const auto& item = current_checklist_->items[current_item_index_];
    
    // Normalize response (lowercase, trim)
    std::string normalized = response;
    std::transform(normalized.begin(), normalized.end(), normalized.begin(), ::tolower);
    
    // Check against all valid responses
    for (const auto& valid : item.valid_responses) {
        std::string valid_normalized = valid;
        std::transform(valid_normalized.begin(), valid_normalized.end(), valid_normalized.begin(), ::tolower);
        
        if (normalized.find(valid_normalized) != std::string::npos ||
            valid_normalized.find(normalized) != std::string::npos) {
            return true;
        }
    }
    
    return false;
}

} // namespace disco
