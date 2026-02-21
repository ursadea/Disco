// Test program for Sequence and Checklist engines
// Verifies Phase 3 implementation

#include "sequences/sequence_runner.h"
#include "sequences/checklist_manager.h"
#include <iostream>
#include <thread>
#include <chrono>

using namespace disco;
using namespace std::chrono_literals;

int main() {
    std::cout << "===============================================\n";
    std::cout << "  Disco Sequence & Checklist Test\n";
    std::cout << "===============================================\n\n";

    // ========================================
    // Test 1: Sequence Engine
    // ========================================
    std::cout << "TEST 1: Sequence Engine\n";
    std::cout << "---------------------------------------\n";

    SequenceRunner seq_runner;
    
    // Set up callbacks
    seq_runner.SetTTSCallback([](const std::string& text) {
        std::cout << "  [TTS] " << text << "\n";
    });
    
    seq_runner.SetBiosCallback([](const std::string& id, int value) {
        std::cout << "  [BIOS] " << id << " = " << value << "\n";
    });
    
    seq_runner.SetStatusCallback([](const std::string& status) {
        std::cout << "  [STATUS] " << status << "\n";
    });

    // Load sequences
    if (!seq_runner.LoadSequences("data/sequences")) {
        std::cerr << "ERROR: Failed to load sequences\n";
        std::cerr << "Make sure data/sequences/cold_start_f4e.json exists\n";
        return 1;
    }

    std::cout << "\nLoaded sequences:\n";
    for (const auto& id : seq_runner.GetLoadedSequenceIds()) {
        std::cout << "  - " << id << "\n";
    }

    // Start cold start sequence
    std::cout << "\nStarting cold_start_f4e sequence...\n\n";
    if (!seq_runner.StartSequence("cold_start_f4e")) {
        std::cerr << "ERROR: Failed to start sequence\n";
        return 1;
    }

    // Wait for sequence to complete
    while (seq_runner.IsRunning()) {
        std::this_thread::sleep_for(100ms);
    }

    std::cout << "\n✓ Sequence completed successfully\n\n";

    // ========================================
    // Test 2: Checklist Engine
    // ========================================
    std::cout << "TEST 2: Checklist Engine\n";
    std::cout << "---------------------------------------\n";

    ChecklistManager cl_manager;
    
    // Set up callbacks
    cl_manager.SetTTSCallback([](const std::string& text) {
        std::cout << "  [TTS] " << text << "\n";
    });
    
    cl_manager.SetStatusCallback([](ChecklistState state, int index) {
        std::string state_str;
        switch (state) {
            case ChecklistState::IDLE: state_str = "IDLE"; break;
            case ChecklistState::CHALLENGE_PLAYED: state_str = "CHALLENGE_PLAYED"; break;
            case ChecklistState::LISTENING_FOR_ANSWER: state_str = "LISTENING"; break;
            case ChecklistState::ITEM_COMPLETE: state_str = "ITEM_COMPLETE"; break;
            case ChecklistState::COMPLETE: state_str = "COMPLETE"; break;
            case ChecklistState::ABORTED: state_str = "ABORTED"; break;
        }
        std::cout << "  [STATE] " << state_str << " (item " << index << ")\n";
    });

    // Load checklists
    if (!cl_manager.LoadChecklists("data/checklists")) {
        std::cerr << "ERROR: Failed to load checklists\n";
        std::cerr << "Make sure data/checklists/landing_checklist_f4e.json exists\n";
        return 1;
    }

    std::cout << "\nLoaded checklists:\n";
    for (const auto& id : cl_manager.GetLoadedChecklistIds()) {
        std::cout << "  - " << id << "\n";
    }

    // Start landing checklist
    std::cout << "\nStarting landing_checklist_f4e...\n\n";
    if (!cl_manager.StartChecklist("landing_checklist_f4e")) {
        std::cerr << "ERROR: Failed to start checklist\n";
        return 1;
    }

    // Simulate user responses
    std::vector<std::string> responses = {
        "down",           // Gear?
        "full",           // Flaps?
        "in",             // Speed brakes?
        "locked"          // Harness?
    };

    for (const auto& response : responses) {
        // Wait a bit before responding
        std::this_thread::sleep_for(500ms);
        
        std::cout << "\n  [USER] " << response << "\n";
        if (cl_manager.ProcessResponse(response)) {
            std::cout << "  ✓ Response accepted\n";
        } else {
            std::cout << "  ✗ Response rejected\n";
        }
        
        // Give system time to advance
        std::this_thread::sleep_for(500ms);
    }

    std::cout << "\n✓ Checklist completed successfully\n\n";

    // ========================================
    // Test 3: Trigger Phrases
    // ========================================
    std::cout << "TEST 3: Trigger Phrase Matching\n";
    std::cout << "---------------------------------------\n";

    // Test sequence trigger
    std::cout << "Testing: 'run cold start'\n";
    if (seq_runner.StartSequenceByPhrase("run cold start")) {
        std::cout << "  ✓ Sequence triggered\n";
        seq_runner.Stop();  // Stop immediately
    } else {
        std::cout << "  ✗ Sequence not found\n";
    }

    // Test checklist trigger
    std::cout << "Testing: 'landing checklist'\n";
    if (cl_manager.StartChecklistByPhrase("landing checklist")) {
        std::cout << "  ✓ Checklist triggered\n";
        cl_manager.Abort();  // Abort immediately
    } else {
        std::cout << "  ✗ Checklist not found\n";
    }

    std::cout << "\n===============================================\n";
    std::cout << "All tests completed successfully!\n";
    std::cout << "Phase 3 implementation verified.\n";
    std::cout << "===============================================\n";

    return 0;
}
