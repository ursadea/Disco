#pragma once

#include "tts/tts_result.h"
#include <string>
#include <vector>
#include <memory>

namespace jester {

// Abstract interface for TTS engines
class ITTSEngine {
public:
    virtual ~ITTSEngine() = default;
    
    // Initialization
    virtual bool Initialize(const std::string& model_path) = 0;
    virtual void Shutdown() = 0;
    
    // Synthesis (synchronous)
    virtual TTSResult Synthesize(const TTSRequest& request) = 0;
    
    // Status
    virtual bool IsReady() const = 0;
    virtual std::string GetEngineName() const = 0;
    
    // Voice management
    virtual bool LoadVoice(const std::string& voice_id, const std::string& voice_path) = 0;
    virtual std::vector<std::string> GetAvailableVoices() const = 0;
    virtual bool SetDefaultVoice(const std::string& voice_id) = 0;
};

} // namespace jester
