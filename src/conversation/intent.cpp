#include "conversation/intent.h"

namespace jester {

std::unique_ptr<Intent> Intent::Create(Type type) {
    switch (type) {
        case Type::COMMAND:
            return std::make_unique<CommandIntent>();
        case Type::QUERY:
            return std::make_unique<QueryIntent>();
        case Type::TRAINING:
            return std::make_unique<TrainingIntent>();
        case Type::CHECKLIST_RESPONSE:
            return std::make_unique<ChecklistResponseIntent>();
        case Type::MODE_SWITCH:
            return std::make_unique<ModeSwitchIntent>();
        default:
            return std::make_unique<Intent>();
    }
}

const char* IntentTypeToString(Intent::Type type) {
    switch (type) {
        case Intent::Type::COMMAND: return "COMMAND";
        case Intent::Type::QUERY: return "QUERY";
        case Intent::Type::TRAINING: return "TRAINING";
        case Intent::Type::CHECKLIST_RESPONSE: return "CHECKLIST_RESPONSE";
        case Intent::Type::MODE_SWITCH: return "MODE_SWITCH";
        case Intent::Type::CONFIRMATION: return "CONFIRMATION";
        case Intent::Type::NEGATION: return "NEGATION";
        case Intent::Type::CORRECTION: return "CORRECTION";
        case Intent::Type::UNKNOWN: return "UNKNOWN";
        default: return "INVALID";
    }
}

const char* QueryTypeToString(QueryIntent::QueryType type) {
    switch (type) {
        case QueryIntent::QueryType::STATE: return "STATE";
        case QueryIntent::QueryType::PROCEDURE: return "PROCEDURE";
        case QueryIntent::QueryType::CAPABILITY: return "CAPABILITY";
        case QueryIntent::QueryType::STATUS: return "STATUS";
        default: return "INVALID";
    }
}

} // namespace jester
