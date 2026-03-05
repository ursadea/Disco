#include "sequences/checklist.h"
#include <fstream>
#include <iostream>

namespace disco {

ChecklistItem ChecklistItem::FromJson(const nlohmann::json& j) {
    ChecklistItem item;
    
    item.challenge = j.value("challenge", "");
    item.confirmation = j.value("confirmation", "");
    item.timeout_sec = j.value("timeout_sec", 10);
    
    if (j.contains("valid_responses") && j["valid_responses"].is_array()) {
        for (const auto& resp : j["valid_responses"]) {
            if (resp.is_string()) {
                item.valid_responses.push_back(resp.get<std::string>());
            }
        }
    }
    
    return item;
}

Checklist Checklist::FromJson(const nlohmann::json& j) {
    Checklist cl;
    
    cl.id = j.value("id", "");
    cl.display_name = j.value("display_name", "");
    cl.trigger_phrase = j.value("trigger_phrase", "");
    
    if (j.contains("items") && j["items"].is_array()) {
        for (const auto& item_json : j["items"]) {
            cl.items.push_back(ChecklistItem::FromJson(item_json));
        }
    }
    
    return cl;
}

std::vector<Checklist> Checklist::LoadFromFile(const std::string& filepath) {
    std::vector<Checklist> checklists;
    
    try {
        std::ifstream file(filepath);
        if (!file.is_open()) {
            std::cerr << "Failed to open checklist file: " << filepath << "\n";
            return checklists;
        }
        
        nlohmann::json j;
        file >> j;
        
        // Support both single checklist and array of checklists
        if (j.is_array()) {
            for (const auto& cl_json : j) {
                checklists.push_back(Checklist::FromJson(cl_json));
            }
        } else if (j.is_object()) {
            checklists.push_back(Checklist::FromJson(j));
        }
    }
    catch (const std::exception& e) {
        std::cerr << "Exception loading checklist from " << filepath << ": " << e.what() << "\n";
    }
    
    return checklists;
}

} // namespace disco
