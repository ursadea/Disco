#include "sequences/sequence.h"
#include <fstream>
#include <iostream>

namespace disco {

std::string SequenceStep::description() const {
    switch (type) {
        case SequenceStepType::TTS:
            return "TTS: " + text;
        case SequenceStepType::BIOS:
            return "BIOS: " + bios_id + " = " + std::to_string(bios_value);
        case SequenceStepType::DELAY:
            return "Delay: " + std::to_string(delay_after_ms) + "ms";
        default:
            return "Unknown step type";
    }
}

SequenceStep SequenceStep::FromJson(const nlohmann::json& j) {
    SequenceStep step;
    
    std::string type_str = j.value("type", "");
    if (type_str == "tts") {
        step.type = SequenceStepType::TTS;
        step.text = j.value("text", "");
    }
    else if (type_str == "bios") {
        step.type = SequenceStepType::BIOS;
        step.bios_id = j.value("id", "");
        step.bios_value = j.value("value", 0);
    }
    else if (type_str == "delay") {
        step.type = SequenceStepType::DELAY;
    }
    
    step.delay_after_ms = j.value("delay_after_ms", 0);
    
    return step;
}

Sequence Sequence::FromJson(const nlohmann::json& j) {
    Sequence seq;
    
    seq.id = j.value("id", "");
    seq.display_name = j.value("display_name", "");
    seq.trigger_phrase = j.value("trigger_phrase", "");
    
    if (j.contains("steps") && j["steps"].is_array()) {
        for (const auto& step_json : j["steps"]) {
            seq.steps.push_back(SequenceStep::FromJson(step_json));
        }
    }
    
    return seq;
}

std::vector<Sequence> Sequence::LoadFromFile(const std::string& filepath) {
    std::vector<Sequence> sequences;
    
    try {
        std::ifstream file(filepath);
        if (!file.is_open()) {
            std::cerr << "Failed to open sequence file: " << filepath << "\n";
            return sequences;
        }
        
        nlohmann::json j;
        file >> j;
        
        // Support both single sequence and array of sequences
        if (j.is_array()) {
            for (const auto& seq_json : j) {
                sequences.push_back(Sequence::FromJson(seq_json));
            }
        } else if (j.is_object()) {
            sequences.push_back(Sequence::FromJson(j));
        }
    }
    catch (const std::exception& e) {
        std::cerr << "Exception loading sequence from " << filepath << ": " << e.what() << "\n";
    }
    
    return sequences;
}

} // namespace disco
