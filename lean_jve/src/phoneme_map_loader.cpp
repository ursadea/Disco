#include "lean_jve/phoneme_map_loader.h"
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>

namespace LeanJVE {

// Minimal JSON string unescaper
static std::string UnescapeJsonString(const std::string& s) {
    std::string result;
    result.reserve(s.size());
    
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '\\' && i + 1 < s.size()) {
            switch (s[i+1]) {
                case '"':  result += '"';  i++; break;
                case '\\': result += '\\'; i++; break;
                case 'n':  result += '\n'; i++; break;
                case 'r':  result += '\r'; i++; break;
                case 't':  result += '\t'; i++; break;
                case 'u': {
                    // \uXXXX → UTF-8
                    if (i + 5 < s.size()) {
                        unsigned int cp = 0;
                        for (int j = 0; j < 4; j++) {
                            char c = s[i+2+j];
                            cp = cp * 16 + (
                                c >= '0' && c <= '9' ? c - '0' :
                                c >= 'a' && c <= 'f' ? c - 'a' + 10 :
                                c >= 'A' && c <= 'F' ? c - 'A' + 10 : 0
                            );
                        }
                        // Encode codepoint as UTF-8
                        if (cp < 0x80) {
                            result += (char)cp;
                        } else if (cp < 0x800) {
                            result += (char)(0xC0 | (cp >> 6));
                            result += (char)(0x80 | (cp & 0x3F));
                        } else {
                            result += (char)(0xE0 | (cp >> 12));
                            result += (char)(0x80 | ((cp >> 6) & 0x3F));
                            result += (char)(0x80 | (cp & 0x3F));
                        }
                        i += 5;
                    }
                    break;
                }
                default: result += s[i]; break;
            }
        } else {
            result += s[i];
        }
    }
    return result;
}

bool PhonemeMapLoader::LoadFromModelConfig(
    const std::string& configPath,
    std::unordered_map<std::string, int64_t>& outMap,
    int64_t& outBosId,
    int64_t& outEosId,
    int64_t& outPadId)
{
    std::ifstream file(configPath);
    if (!file.is_open()) {
        std::cerr << "Cannot open config: " << configPath << std::endl;
        return false;
    }
    
    // Read entire file
    std::string content((std::istreambuf_iterator<char>(file)),
                         std::istreambuf_iterator<char>());
    file.close();
    
    // Find "phoneme_id_map" section
    size_t mapStart = content.find("\"phoneme_id_map\"");
    if (mapStart == std::string::npos) {
        std::cerr << "phoneme_id_map not found in config" << std::endl;
        return false;
    }
    
    // Find the opening { of the map
    size_t braceOpen = content.find('{', mapStart);
    if (braceOpen == std::string::npos) return false;
    
    // Find matching closing }
    int depth = 0;
    size_t braceClose = braceOpen;
    for (size_t i = braceOpen; i < content.size(); i++) {
        if (content[i] == '{') depth++;
        else if (content[i] == '}') {
            depth--;
            if (depth == 0) { braceClose = i; break; }
        }
    }
    
    std::string mapSection = content.substr(braceOpen + 1, braceClose - braceOpen - 1);
    
    // Parse "key": [id, ...] pairs
    // phoneme_id_map values are arrays, but we take the first element
    outMap.clear();
    outBosId = 1;
    outEosId = 2;
    outPadId = 0;
    
    size_t pos = 0;
    while (pos < mapSection.size()) {
        // Find next "key"
        size_t keyStart = mapSection.find('"', pos);
        if (keyStart == std::string::npos) break;
        
        size_t keyEnd = mapSection.find('"', keyStart + 1);
        if (keyEnd == std::string::npos) break;
        
        std::string rawKey = mapSection.substr(keyStart + 1, keyEnd - keyStart - 1);
        std::string key = UnescapeJsonString(rawKey);
        
        // Find the array [ after the colon
        size_t colon = mapSection.find(':', keyEnd);
        if (colon == std::string::npos) break;
        
        size_t arrOpen = mapSection.find('[', colon);
        if (arrOpen == std::string::npos) break;
        
        size_t arrClose = mapSection.find(']', arrOpen);
        if (arrClose == std::string::npos) break;
        
        // Parse first integer from array
        std::string arrContent = mapSection.substr(arrOpen + 1, arrClose - arrOpen - 1);
        
        try {
            // Trim and parse first number
            size_t numStart = arrContent.find_first_not_of(" \t\n\r");
            if (numStart != std::string::npos) {
                int64_t id = std::stoll(arrContent.substr(numStart));
                outMap[key] = id;
                
                // Track special tokens
                if (key == "^") outBosId = id;
                else if (key == "$") outEosId = id;
                else if (key == "_") outPadId = id;
            }
        } catch (...) {
            // Skip unparseable entries
        }
        
        pos = arrClose + 1;
    }
    
    std::cout << "Loaded " << outMap.size() << " phoneme entries" << std::endl;
    std::cout << "  BOS=" << outBosId << " EOS=" << outEosId 
              << " PAD=" << outPadId << std::endl;
    
    return !outMap.empty();
}

} // namespace LeanJVE
