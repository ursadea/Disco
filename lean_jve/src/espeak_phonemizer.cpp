#include "lean_jve/espeak_phonemizer.h"
#include <iostream>
#include <cstring>

// Include eSpeak-ng header
extern "C" {
    #include <espeak-ng/speak_lib.h>
}

namespace LeanJVE {

// Static storage for collected phonemes during synthesis
static std::vector<std::string> g_collectedPhonemes;
static bool g_collecting = false;

// Synthesis callback to capture phoneme events
static int SynthCallback(short* wav, int numsamples, espeak_EVENT* events) {
    if (!g_collecting || !events) return 0;
    for (int i = 0; events[i].type != espeakEVENT_LIST_TERMINATED; ++i) {
        if (events[i].type == espeakEVENT_PHONEME) {
            const char* s = events[i].id.string;
            if (s && s[0] != '\0') {
                g_collectedPhonemes.emplace_back(s);
            }
        }
    }
    return 0;
}

ESpeakPhonemizer::ESpeakPhonemizer()
    : initialized_(false)
    , dataPath_("")
{
}

ESpeakPhonemizer::~ESpeakPhonemizer() {
    if (initialized_) {
        espeak_Terminate();
    }
}

bool ESpeakPhonemizer::Initialize(const std::string& dataPath) {
    if (initialized_) {
        return true;
    }
    
    // Set data path
    if (!dataPath.empty()) {
        dataPath_ = dataPath;
    } else {
        // Default relative path
        dataPath_ = "espeak-ng-data";
    }
    
    std::cout << "Initializing eSpeak-ng..." << std::endl;
    std::cout << "  Data path: " << dataPath_ << std::endl;
    
    // Initialize eSpeak-ng
    int result = espeak_Initialize(
        AUDIO_OUTPUT_SYNCHRONOUS,  // Don't generate audio
        0,                          // Buffer length (0 = default)
        dataPath_.c_str(),          // Data path
        0                           // Options
    );
    
    if (result == -1) {
        std::cerr << "Failed to initialize eSpeak-ng" << std::endl;
        std::cerr << "  Check that espeak-ng-data folder exists at: " << dataPath_ << std::endl;
        return false;
    }
    
    // Set default voice
    espeak_SetVoiceByName("en-us");
    // Install synth callback for phoneme event collection
    espeak_SetSynthCallback(SynthCallback);
    
    initialized_ = true;
    std::cout << "eSpeak-ng initialized" << std::endl;
    
    return true;
}

std::string ESpeakPhonemizer::TextToPhonemes(const std::string& text) {
    if (!initialized_) {
        std::cerr << "eSpeak-ng not initialized" << std::endl;
        return "";
    }

    if (text.empty()) {
        return "";
    }

    // CRITICAL: Model has phoneme_type="espeak", so use IPA mode
    // IPA mode produces Unicode symbols (ɹ, ə, ɪ, ˈ, etc.) that match phoneme_id_map
    const char* textPtr = text.c_str();
    const char* phonemes = espeak_TextToPhonemes(
        (const void**)&textPtr,
        espeakCHARS_UTF8,
        espeakPHONEMES_IPA  // IPA mode (not TEXT mode!)
    );

    if (!phonemes) {
        std::cerr << "Failed to get phonemes for: " << text << std::endl;
        return "";
    }

    std::string result(phonemes);

    // Debug output
    std::cout << "  \"" << text << "\" -> [" << result << "]" << std::endl;

    return result;
}

std::vector<std::string> ESpeakPhonemizer::GetPhonemeCodepoints(const std::string& text) {
    std::vector<std::string> empty;
    if (!initialized_) return empty;

    g_collectedPhonemes.clear();
    g_collecting = true;

    unsigned int flags = espeakCHARS_UTF8 | espeakPHONEMES | espeakENDPAUSE;

    espeak_Synth(
        text.c_str(),
        (int)text.size() + 1,
        0,
        POS_CHARACTER,
        0,
        flags,
        nullptr,
        nullptr
    );

    espeak_Synchronize();
    g_collecting = false;

    // g_collectedPhonemes already contains UTF-8 strings (one phoneme per entry)
    return g_collectedPhonemes;
}

void ESpeakPhonemizer::SetVoice(const std::string& voice) {
    if (initialized_) {
        espeak_SetVoiceByName(voice.c_str());
    }
}

} // namespace LeanJVE

std::cout << "\n=== RAW ID TEST START ===" << std::endl;
std::vector<int64_t> ids = {1, 20, 0, 18, 0, 24, 0, 24, 0, 27, 0, 2};
std::cout << "[RawIDTest] Using ID sequence: ";
for (auto v : ids) std::cout << v << " ";
std::cout << std::endl;

std::vector<float> lengthScales = {1.0f, 1.4f, 1.8f, 2.2f, 2.6f};
std::vector<float> noiseScales = {0.5f, 0.67f, 0.8f};
int64_t inputLen = ids.size();
for (float ls : lengthScales) {
    for (float ns : noiseScales) {
        std::vector<float> outAudio;
        bool ok = tts.RunInferenceWithAllParams(ids, inputLen, ls, ns, 0.8f, outAudio);
        std::string fname = "rawid_hello_len" + std::to_string(inputLen) + "_ls" + std::to_string((int)(ls*10)) + "_ns" + std::to_string((int)(ns*100)) + ".wav";
        if (ok) {
            if (WriteWAV(fname, outAudio, 22050)) {
                std::cout << "[RawIDTest] Wrote " << fname << std::endl;
            } else {
                std::cerr << "[RawIDTest] Failed to write " << fname << std::endl;
            }
        } else {
            std::cerr << "[RawIDTest] Inference failed: " << fname << std::endl;
        }
    }
}
std::cout << "=== RAW ID TEST END ===" << std::endl;

std::cout << "========================================" << std::endl;
std::cout << "TTS test complete!" << std::endl;
std::cout << "========================================" << std::endl;

    // RAW ID TEST BLOCK HERE

    return 0;
}
