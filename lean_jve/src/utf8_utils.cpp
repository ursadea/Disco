#include "lean_jve/utf8_utils.h"
#include <cstdio>

namespace LeanJVE {

// Decode one UTF-8 codepoint from str at position pos.
// Advances pos past the codepoint. Returns 0xFFFD on error.
static uint32_t DecodeOne(const std::string& str, size_t& pos) {
    if (pos >= str.size()) return 0;
    
    unsigned char c = (unsigned char)str[pos];
    uint32_t cp;
    int extra;
    
    if (c < 0x80)       { cp = c;        extra = 0; }
    else if (c < 0xC0)  { pos++; return 0xFFFD; }  // continuation byte - error
    else if (c < 0xE0)  { cp = c & 0x1F; extra = 1; }
    else if (c < 0xF0)  { cp = c & 0x0F; extra = 2; }
    else                { cp = c & 0x07; extra = 3; }
    
    pos++;
    
    for (int i = 0; i < extra; i++) {
        if (pos >= str.size()) return 0xFFFD;
        unsigned char cc = (unsigned char)str[pos];
        if ((cc & 0xC0) != 0x80) return 0xFFFD;  // not a continuation byte
        cp = (cp << 6) | (cc & 0x3F);
        pos++;
    }
    
    return cp;
}

std::u32string UTF8ToU32(const std::string& utf8) {
    std::u32string result;
    size_t pos = 0;
    while (pos < utf8.size()) {
        uint32_t cp = DecodeOne(utf8, pos);
        if (cp != 0xFFFD) {
            result += (char32_t)cp;
        }
    }
    return result;
}

std::string U32ToUTF8(const std::u32string& u32) {
    std::string result;
    for (char32_t cp : u32) {
        if (cp < 0x80) {
            result += (char)cp;
        } else if (cp < 0x800) {
            result += (char)(0xC0 | (cp >> 6));
            result += (char)(0x80 | (cp & 0x3F));
        } else if (cp < 0x10000) {
            result += (char)(0xE0 | (cp >> 12));
            result += (char)(0x80 | ((cp >> 6) & 0x3F));
            result += (char)(0x80 | (cp & 0x3F));
        } else {
            result += (char)(0xF0 | (cp >> 18));
            result += (char)(0x80 | ((cp >> 12) & 0x3F));
            result += (char)(0x80 | ((cp >> 6)  & 0x3F));
            result += (char)(0x80 | (cp & 0x3F));
        }
    }
    return result;
}

std::vector<int64_t> MatchPhonemes(
    const std::u32string& input,
    const std::unordered_map<std::u32string, int64_t>& map,
    int maxTokenLen)
{
    std::vector<int64_t> ids;
    size_t i = 0;
    int matched = 0, skipped = 0;
    
    while (i < input.size()) {
        bool found = false;
        
        // Try longest match first
        for (int len = maxTokenLen; len >= 1 && !found; --len) {
            if (i + len > input.size()) continue;
            
            std::u32string candidate = input.substr(i, len);
            
            auto it = map.find(candidate);
            if (it != map.end()) {
                ids.push_back(it->second);
                i += len;
                found = true;
                matched++;
            }
        }
        
        if (!found) {
            // Log skipped codepoint
            std::printf("  SKIP U+%04X\n", (unsigned)input[i]);
            i++;
            skipped++;
        }
    }
    
    std::printf("  Matched: %d, Skipped: %d\n", matched, skipped);
    return ids;
}

} // namespace LeanJVE
