#pragma once

#include <string>
#include <vector>
#include <chrono>

namespace jester {

// TTS synthesis request
struct TTSRequest {
    std::string text;
    std::string voice_id;  // Which crew member is speaking
    float rate;            // Speaking rate (0.5 - 2.0)
    float pitch;           // Pitch adjustment (-12 to +12 semitones)
    float volume;          // Volume (0.0 - 1.0)
    int priority;          // Higher = more important (0-10)
    
    TTSRequest()
        : rate(1.0f)
        , pitch(0.0f)
        , volume(1.0f)
        , priority(5) {
    }
};

// TTS synthesis result
struct TTSResult {
    std::vector<float> audio_samples;
    int sample_rate;
    std::chrono::milliseconds generation_time;
    
    TTSResult()
        : sample_rate(22050)
        , generation_time(0) {
    }
    
    bool IsValid() const { 
        return !audio_samples.empty(); 
    }
    
    float GetDuration() const {
        if (audio_samples.empty() || sample_rate == 0) {
            return 0.0f;
        }
        return audio_samples.size() / static_cast<float>(sample_rate);
    }
};

} // namespace jester
