#include "sequences/sequence_runner.h"
#include <iostream>
#include <chrono>
#include <thread>
#include <filesystem>

namespace fs = std::filesystem;
using namespace std::chrono_literals;

namespace disco {

SequenceRunner::SequenceRunner() = default;

SequenceRunner::~SequenceRunner() {
    Stop();
    if (thread_.joinable()) {
        thread_.join();
    }
}

bool SequenceRunner::LoadSequences(const std::string& data_dir) {
    if (!fs::exists(data_dir) || !fs::is_directory(data_dir)) {
        std::cerr << "[SequenceRunner] Directory not found: " << data_dir << "\n";
        return false;
    }
    
    int loaded_count = 0;
    
    for (const auto& entry : fs::directory_iterator(data_dir)) {
        if (entry.path().extension() == ".json") {
            if (LoadSequence(entry.path().string())) {
                loaded_count++;
            }
        }
    }
    
    std::cout << "[SequenceRunner] Loaded " << loaded_count << " sequences from " << data_dir << "\n";
    return loaded_count > 0;
}

bool SequenceRunner::LoadSequence(const std::string& filepath) {
    auto sequences = Sequence::LoadFromFile(filepath);
    
    for (const auto& seq : sequences) {
        if (seq.id.empty()) {
            std::cerr << "[SequenceRunner] Skipping sequence with empty ID from " << filepath << "\n";
            continue;
        }
        
        sequences_[seq.id] = seq;
        std::cout << "[SequenceRunner] Loaded sequence: " << seq.display_name 
                  << " (ID: " << seq.id << ", Trigger: '" << seq.trigger_phrase << "')\n";
    }
    
    return !sequences.empty();
}

bool SequenceRunner::StartSequence(const std::string& sequence_id) {
    if (running_.load()) {
        std::cerr << "[SequenceRunner] A sequence is already running\n";
        return false;
    }
    
    auto it = sequences_.find(sequence_id);
    if (it == sequences_.end()) {
        std::cerr << "[SequenceRunner] Sequence not found: " << sequence_id << "\n";
        return false;
    }
    
    // Wait for previous thread to finish
    if (thread_.joinable()) {
        thread_.join();
    }
    
    std::cout << "[SequenceRunner] Starting sequence: " << it->second.display_name << "\n";
    
    thread_ = std::thread(&SequenceRunner::RunThread, this, it->second);
    
    return true;
}

bool SequenceRunner::StartSequenceByPhrase(const std::string& trigger_phrase) {
    // Normalize the phrase (lowercase, trim)
    std::string normalized = trigger_phrase;
    std::transform(normalized.begin(), normalized.end(), normalized.begin(), ::tolower);
    
    // Find matching sequence
    for (const auto& [id, seq] : sequences_) {
        std::string seq_phrase = seq.trigger_phrase;
        std::transform(seq_phrase.begin(), seq_phrase.end(), seq_phrase.begin(), ::tolower);
        
        if (seq_phrase.find(normalized) != std::string::npos ||
            normalized.find(seq_phrase) != std::string::npos) {
            return StartSequence(id);
        }
    }
    
    return false;
}

void SequenceRunner::Stop() {
    if (!running_.load()) {
        return;
    }
    
    std::cout << "[SequenceRunner] Aborting sequence\n";
    abort_.store(true);
    
    // Wait for thread to finish
    if (thread_.joinable()) {
        thread_.join();
    }
}

std::string SequenceRunner::GetCurrentStepDescription() const {
    std::lock_guard<std::mutex> lock(current_step_mutex_);
    return current_step_;
}

std::string SequenceRunner::GetCurrentSequenceName() const {
    std::lock_guard<std::mutex> lock(current_step_mutex_);
    return current_sequence_name_;
}

std::vector<std::string> SequenceRunner::GetLoadedSequenceIds() const {
    std::vector<std::string> ids;
    ids.reserve(sequences_.size());
    
    for (const auto& [id, seq] : sequences_) {
        ids.push_back(id);
    }
    
    return ids;
}

void SequenceRunner::RunThread(Sequence seq) {
    running_.store(true);
    abort_.store(false);
    
    {
        std::lock_guard<std::mutex> lock(current_step_mutex_);
        current_sequence_name_ = seq.display_name;
    }
    
    if (status_callback_) {
        status_callback_("Sequence started: " + seq.display_name);
    }
    
    for (size_t i = 0; i < seq.steps.size(); ++i) {
        // Check for abort
        if (abort_.load()) {
            std::cout << "[SequenceRunner] Sequence aborted at step " << (i + 1) << "\n";
            break;
        }
        
        const auto& step = seq.steps[i];
        
        // Update current step for UI
        {
            std::lock_guard<std::mutex> lock(current_step_mutex_);
            current_step_ = step.description();
        }
        
        std::cout << "[SequenceRunner] Step " << (i + 1) << "/" << seq.steps.size() 
                  << ": " << step.description() << "\n";
        
        // Execute step based on type
        switch (step.type) {
            case SequenceStepType::TTS:
                if (tts_callback_) {
                    tts_callback_(step.text);
                    // Wait for TTS to complete (blocking)
                    // In a real implementation, we'd wait for TTS completion callback
                } else {
                    std::cout << "[SequenceRunner] TTS callback not set\n";
                }
                break;
                
            case SequenceStepType::BIOS:
                if (bios_callback_) {
                    bios_callback_(step.bios_id, step.bios_value);
                } else {
                    std::cout << "[SequenceRunner] BIOS callback not set\n";
                }
                break;
                
            case SequenceStepType::DELAY:
                // Pure delay step (no action)
                break;
        }
        
        // Delay after step
        if (step.delay_after_ms > 0) {
            std::this_thread::sleep_for(std::chrono::milliseconds(step.delay_after_ms));
        }
    }
    
    {
        std::lock_guard<std::mutex> lock(current_step_mutex_);
        current_step_ = "";
    }
    
    if (!abort_.load()) {
        std::cout << "[SequenceRunner] Sequence complete: " << seq.display_name << "\n";
        if (status_callback_) {
            status_callback_("Sequence complete: " + seq.display_name);
        }
    }
    
    running_.store(false);
}

} // namespace disco
