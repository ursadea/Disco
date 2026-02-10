#pragma once

#include "asr/asr_result.h"
#include <string>
#include <vector>
#include <memory>

namespace jester {

// Abstract interface for ASR engines
class IASREngine {
public:
    virtual ~IASREngine() = default;
    
    // Initialization
    virtual bool Initialize(const std::string& model_path) = 0;
    virtual void Shutdown() = 0;
    
    // Recognition (synchronous)
    virtual ASRResult Recognize(const float* audio_samples, size_t sample_count) = 0;
    
    // Status
    virtual bool IsReady() const = 0;
    virtual std::string GetEngineName() const = 0;
    virtual std::string GetModelInfo() const = 0;
    
    // Language support
    virtual bool SetLanguage(const std::string& language_code) = 0;
    virtual std::vector<std::string> GetSupportedLanguages() const = 0;
};

} // namespace jester
