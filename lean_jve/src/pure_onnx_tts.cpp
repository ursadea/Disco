#include "lean_jve/pure_onnx_tts.h"
#include "lean_jve/phoneme_map_loader.h"
#include "lean_jve/utf8_utils.h"
#include <iostream>
#include <fstream>
#include <algorithm>
#include <cctype>
#include <sstream>

namespace LeanJVE {

PureOnnxTTS::PureOnnxTTS()
    : sampleRate_(22050)
    , noiseScale_(0.667f)
    , lengthScale_(1.0f)
    , noiseW_(0.8f)
    , maxTokenLen_(1)
    , bosId_(1)
    , eosId_(2)
    , padId_(0)
    , initialized_(false)
{
}

bool PureOnnxTTS::RunInferenceWithAllParams(const std::vector<int64_t>& phonemeIds,
                                           int64_t inputLengthOverride,
                                           float lengthScaleOverride,
                                           float noiseScaleOverride,
                                           float noiseWOverride,
                                           std::vector<float>& audio) {
    float origLength = lengthScale_;
    float origNoise = noiseScale_;
    float origNoiseW = noiseW_;

    lengthScale_ = lengthScaleOverride;
    noiseScale_ = noiseScaleOverride;
    noiseW_ = noiseWOverride;

    bool ok = RunInferenceWithParams(phonemeIds, inputLengthOverride, lengthScaleOverride, audio);

    lengthScale_ = origLength;
    noiseScale_ = origNoise;
    noiseW_ = origNoiseW;
    return ok;
}

// Utility: dump ONNX input names/shapes (for diagnostics)
void DumpOnnxInputs(Ort::Session* session, Ort::AllocatorWithDefaultOptions& allocator) {
    size_t numInputs = session->GetInputCount();
    std::cout << "ONNX inputs: " << numInputs << std::endl;
    for (size_t i = 0; i < numInputs; ++i) {
        char* name = session->GetInputName(i, allocator);
        auto info = session->GetInputTypeInfo(i).GetTensorTypeAndShapeInfo();
        auto shape = info.GetShape();
        std::cout << " Input[" << i << "] name='" << name << "' shape=(";
        for (size_t d = 0; d < shape.size(); ++d) {
            std::cout << shape[d];
            if (d + 1 < shape.size()) std::cout << ",";
        }
        std::cout << ")" << std::endl;
        allocator.Free(name);
    }
}

std::vector<int64_t> PureOnnxTTS::GetPhonemeIds(const std::string& text) {
    return TextToPhonemeIds(text);
}

bool PureOnnxTTS::RunInferenceWithParams(const std::vector<int64_t>& phonemeIds,
                                         int64_t inputLengthOverride,
                                         float lengthScaleOverride,
                                         std::vector<float>& audio) {
    // Backup original scales
    float origLengthScale = lengthScale_;
    lengthScale_ = lengthScaleOverride;

    // Run inference but override input_lengths if requested
    try {
        auto memoryInfo = Ort::MemoryInfo::CreateCpu(
            OrtArenaAllocator,
            OrtMemTypeDefault
        );

        std::vector<int64_t> inputShape = {1, static_cast<int64_t>(phonemeIds.size())};
        std::vector<int64_t> phonemeIdsCopy = phonemeIds;

        Ort::Value inputTensor = Ort::Value::CreateTensor<int64_t>(
            memoryInfo,
            phonemeIdsCopy.data(),
            phonemeIdsCopy.size(),
            inputShape.data(),
            inputShape.size()
        );

        // Input lengths tensor: [1]
        std::vector<int64_t> inputLengths = {inputLengthOverride};
        std::vector<int64_t> lengthsShape = {1};

        Ort::Value lengthsTensor = Ort::Value::CreateTensor<int64_t>(
            memoryInfo,
            inputLengths.data(),
            inputLengths.size(),
            lengthsShape.data(),
            lengthsShape.size()
        );

        // Scales tensor: [noise_scale, length_scale, noise_w]
        std::vector<float> scales = {noiseScale_, lengthScale_, noiseW_};
        std::vector<int64_t> scalesShape = {3};

        Ort::Value scalesTensor = Ort::Value::CreateTensor<float>(
            memoryInfo,
            scales.data(),
            scales.size(),
            scalesShape.data(),
            scalesShape.size()
        );

        const char* inputNames[] = {"input", "input_lengths", "scales"};
        const char* outputNames[] = {"output"};

        std::vector<Ort::Value> inputTensors;
        inputTensors.push_back(std::move(inputTensor));
        inputTensors.push_back(std::move(lengthsTensor));
        inputTensors.push_back(std::move(scalesTensor));

        auto outputTensors = session_->Run(
            Ort::RunOptions{nullptr},
            inputNames,
            inputTensors.data(),
            3,
            outputNames,
            1
        );

        float* audioData = outputTensors[0].GetTensorMutableData<float>();
        auto shape = outputTensors[0].GetTensorTypeAndShapeInfo().GetShape();

        size_t audioSize = 1;
        for (auto dim : shape) audioSize *= dim;

        audio.assign(audioData, audioData + audioSize);

        // Restore lengthScale
        lengthScale_ = origLengthScale;
        return true;

    } catch (const Ort::Exception& e) {
        std::cerr << "ONNX inference error: " << e.what() << std::endl;
        lengthScale_ = origLengthScale;
        return false;
    }
}

PureOnnxTTS::~PureOnnxTTS() {
    // RAII cleanup
}

bool PureOnnxTTS::LoadConfig(const std::string& configPath) {
    std::ifstream file(configPath);
    if (!file.is_open()) {
        std::cerr << "Failed to open config: " << configPath << std::endl;
        return false;
    }
    
    // Read entire file
    std::string content((std::istreambuf_iterator<char>(file)),
                        std::istreambuf_iterator<char>());
    
    // Simple JSON parsing for sample_rate
    size_t pos = content.find("\"sample_rate\"");
    if (pos != std::string::npos) {
        size_t colon = content.find(":", pos);
        size_t comma = content.find_first_of(",}", colon);
        std::string value = content.substr(colon + 1, comma - colon - 1);
        
        // Trim whitespace
        value.erase(0, value.find_first_not_of(" \t\n\r"));
        value.erase(value.find_last_not_of(" \t\n\r") + 1);
        
        sampleRate_ = std::stoi(value);
    }
    
    std::cout << "Loaded config: sample_rate = " << sampleRate_ << std::endl;

    // Parse phoneme_type if present
    size_t ptype = content.find("\"phoneme_type\"");
    if (ptype != std::string::npos) {
        size_t colon = content.find(":", ptype);
        size_t comma = content.find_first_of(",}\n\r", colon);
        std::string v = content.substr(colon + 1, comma - colon - 1);
        v.erase(0, v.find_first_not_of(" \t\n\r\""));
        v.erase(v.find_last_not_of(" \t\n\r\"") + 1);
        phonemeType_ = v;
    }
    std::cout << "Loaded config: phoneme_type = " << phonemeType_ << std::endl;
    
    return true;
}

bool PureOnnxTTS::Initialize(const std::string& modelPath, 
                             const std::string& configPath,
                             const std::string& espeakDataPath) {
    try {
        // Load config
        if (!LoadConfig(configPath)) {
            return false;
        }

        // -------------------------
        // 1. Load phoneme map from JSON (not header!)
        // -------------------------
        std::unordered_map<std::string, int64_t> rawMap;

        if (!PhonemeMapLoader::LoadFromModelConfig(configPath, rawMap, bosId_, eosId_, padId_)) {
            std::cerr << "Failed to load phoneme map" << std::endl;
            return false;
        }

        // Convert map keys to u32string for Unicode-aware matching
        for (const auto& [key, val] : rawMap) {
            phonemeMapU32_[UTF8ToU32(key)] = val;
        }

        // Find max token length in codepoints
        maxTokenLen_ = 1;
        for (const auto& [key, val] : phonemeMapU32_) {
            if ((int)key.size() > maxTokenLen_) {
                maxTokenLen_ = (int)key.size();
            }
        }
        std::cout << "Max token length: " << maxTokenLen_ << " codepoints" << std::endl;

        // -------------------------
        // 2. Initialize eSpeak-ng
        // -------------------------
        phonemizer_ = std::make_unique<ESpeakPhonemizer>();
        if (!phonemizer_->Initialize(espeakDataPath)) {
            std::cerr << "Failed to initialize eSpeak-ng phonemizer" << std::endl;
            return false;
        }

        // -------------------------
        // 3. Initialize ONNX Runtime environment
        // -------------------------
        env_ = std::make_unique<Ort::Env>(
            ORT_LOGGING_LEVEL_WARNING,
            "PureOnnxTTS"
        );

        // Configure session options
        sessionOptions_.SetIntraOpNumThreads(1);
        sessionOptions_.SetGraphOptimizationLevel(
            GraphOptimizationLevel::ORT_ENABLE_EXTENDED
        );

        // Load model
        #ifdef _WIN32
        std::wstring wModelPath(modelPath.begin(), modelPath.end());
        session_ = std::make_unique<Ort::Session>(
            *env_,
            wModelPath.c_str(),
            sessionOptions_
        );
        #else
        session_ = std::make_unique<Ort::Session>(
            *env_,
            modelPath.c_str(),
            sessionOptions_
        );
        #endif

        std::cout << "ONNX TTS model loaded" << std::endl;
        std::cout << "  Sample rate: " << sampleRate_ << " Hz" << std::endl;

        // Dump ONNX input metadata for diagnostics
        DumpOnnxInputs(session_.get(), allocator_);

        // Diagnostic: print special token IDs and sample of phoneme map
        std::cout << "Phoneme tokens: BOS=" << bosId_ << " EOS=" << eosId_ << " PAD=" << padId_ << std::endl;
        int printed = 0;
        std::cout << "Phoneme map (sample):" << std::endl;
        for (const auto& [k, v] : phonemeMapU32_) {
            if (++printed > 20) break;
            std::string utf8 = U32ToUTF8(k);
            std::cout << "  '" << utf8 << "' -> " << v << std::endl;
        }

        // Diagnostic: print ONNX input and output names and shapes
        size_t numInputs = session_->GetInputCount();
        std::cout << "ONNX session inputs: " << numInputs << std::endl;
        for (size_t i = 0; i < numInputs; ++i) {
            char* name = session_->GetInputName(i, allocator_);
            auto info = session_->GetInputTypeInfo(i).GetTensorTypeAndShapeInfo();
            auto shape = info.GetShape();
            std::cout << "  Input[" << i << "] name='" << name << "' shape=(";
            for (size_t d = 0; d < shape.size(); ++d) {
                std::cout << shape[d];
                if (d + 1 < shape.size()) std::cout << ",";
            }
            std::cout << ")" << std::endl;
            allocator_.Free(name);
        }

        initialized_ = true;
        return true;

    } catch (const Ort::Exception& e) {
        std::cerr << "ONNX error: " << e.what() << std::endl;
        return false;
    }
}

std::vector<int64_t> PureOnnxTTS::TextToPhonemeIds(const std::string& text) {
    std::vector<int64_t> ids;

    // Start with BOS token
    ids.push_back(bosId_);

    int matched = 0;
    int skipped = 0;

    if (!phonemeType_.empty() && phonemeType_ == "text") {
        // For 'text' phoneme_type the model expects raw text characters as tokens.
        // Use lowercase input and map each ASCII character to phoneme IDs.
        std::string lower = text;
        for (auto &c : lower) c = (char)std::tolower((unsigned char)c);
        std::cout << "  Using 'text' phoneme_type, characters: " << lower << std::endl;

        for (char c : lower) {
            std::u32string key;
            key.push_back((char32_t)c);
            auto it = phonemeMapU32_.find(key);
            if (it != phonemeMapU32_.end()) {
                ids.push_back(it->second);
                ids.push_back(padId_);
                matched++;
            } else {
                std::printf("  MISS char '%c'\n", c);
                skipped++;
            }
        }
    } else {
        // Default: use eSpeak event-based phoneme collector which returns
        // a vector of UTF-8 strings, one codepoint per phoneme token.
        auto tokens = phonemizer_->GetPhonemeCodepoints(text);
        std::cout << "  Collected phoneme tokens: " << tokens.size() << std::endl;

        for (const auto &tok : tokens) {
            // Convert token (UTF-8 string, 1 codepoint) to u32string key
            auto u32 = UTF8ToU32(tok);
            if (u32.empty()) { skipped++; continue; }
            auto it = phonemeMapU32_.find(u32);
            if (it != phonemeMapU32_.end()) {
                ids.push_back(it->second);
                ids.push_back(padId_);
                matched++;
            } else {
                std::cout << "  MISS token: '" << tok << "'" << std::endl;
                skipped++;
            }
        }
    }

    // End with EOS
    ids.push_back(eosId_);

    std::cout << "  Matched: " << matched << ", Skipped: " << skipped << std::endl;
    std::cout << "  Final sequence length: " << ids.size() << " tokens" << std::endl;

    return ids;
}

bool PureOnnxTTS::RunInference(const std::vector<int64_t>& phonemeIds,
                               std::vector<float>& audio) {
    try {
        auto memoryInfo = Ort::MemoryInfo::CreateCpu(
            OrtArenaAllocator,
            OrtMemTypeDefault
        );

        // Input tensor: phoneme IDs [1, sequence_length]
        std::vector<int64_t> inputShape = {1, static_cast<int64_t>(phonemeIds.size())};

        // Must copy because ONNX needs non-const
        std::vector<int64_t> phonemeIdsCopy = phonemeIds;

        Ort::Value inputTensor = Ort::Value::CreateTensor<int64_t>(
            memoryInfo,
            phonemeIdsCopy.data(),
            phonemeIdsCopy.size(),
            inputShape.data(),
            inputShape.size()
        );

        // Input lengths tensor: [1]
        std::vector<int64_t> inputLengths = {static_cast<int64_t>(phonemeIds.size())};
        std::vector<int64_t> lengthsShape = {1};

        Ort::Value lengthsTensor = Ort::Value::CreateTensor<int64_t>(
            memoryInfo,
            inputLengths.data(),
            inputLengths.size(),
            lengthsShape.data(),
            lengthsShape.size()
        );

        // Scales tensor: [noise_scale, length_scale, noise_w]
        std::vector<float> scales = {noiseScale_, lengthScale_, noiseW_};
        std::vector<int64_t> scalesShape = {3};

        Ort::Value scalesTensor = Ort::Value::CreateTensor<float>(
            memoryInfo,
            scales.data(),
            scales.size(),
            scalesShape.data(),
            scalesShape.size()
        );

        // Input names (for Piper VITS model)
        const char* inputNames[] = {"input", "input_lengths", "scales"};
        const char* outputNames[] = {"output"};

        // Diagnostic: print full ID sequence and input_lengths
        std::cout << "Full phoneme ID sequence (" << phonemeIds.size() << "):";
        for (size_t i = 0; i < phonemeIds.size(); ++i) std::cout << " " << phonemeIds[i];
        std::cout << std::endl;
        std::cout << "Input lengths: " << inputLengths[0] << std::endl;

        std::vector<Ort::Value> inputTensors;
        inputTensors.push_back(std::move(inputTensor));
        inputTensors.push_back(std::move(lengthsTensor));
        inputTensors.push_back(std::move(scalesTensor));

        // Run inference
        auto outputTensors = session_->Run(
            Ort::RunOptions{nullptr},
            inputNames,
            inputTensors.data(),
            3,
            outputNames,
            1
        );

        // Get output audio
        float* audioData = outputTensors[0].GetTensorMutableData<float>();
        auto shape = outputTensors[0].GetTensorTypeAndShapeInfo().GetShape();

        size_t audioSize = 1;
        for (auto dim : shape) {
            audioSize *= dim;
        }

        // CRITICAL: Copy raw float32 output (NO AMPLIFICATION!)
        audio.assign(audioData, audioData + audioSize);

        std::cout << "Generated " << audioSize << " samples (float32, range -1.0 to 1.0)" << std::endl;

        // Debug: Check audio range
        float minVal = *std::min_element(audio.begin(), audio.end());
        float maxVal = *std::max_element(audio.begin(), audio.end());
        std::cout << "  Audio range: [" << minVal << ", " << maxVal << "]" << std::endl;

        // Verify audio is in valid range
        if (minVal < -2.0f || maxVal > 2.0f) {
            std::cerr << "WARNING: Audio out of expected range!" << std::endl;
        }

        return true;

    } catch (const Ort::Exception& e) {
        std::cerr << "ONNX inference error: " << e.what() << std::endl;
        return false;
    }
}

bool PureOnnxTTS::Synthesize(const std::string& text,
                             std::vector<float>& outAudio,
                             int& sampleRate) {
    if (!initialized_) {
        std::cerr << "TTS not initialized" << std::endl;
        return false;
    }
    
    if (text.empty()) {
        std::cerr << "Empty text" << std::endl;
        return false;
    }
    
    std::cout << "Synthesizing: \"" << text << "\"" << std::endl;
    
    // Convert text to phoneme IDs
    auto phonemeIds = TextToPhonemeIds(text);
    
    std::cout << "Phoneme IDs (" << phonemeIds.size() << "): ";
    for (size_t i = 0; i < std::min(phonemeIds.size(), size_t(20)); ++i) {
        std::cout << phonemeIds[i] << " ";
    }
    if (phonemeIds.size() > 20) std::cout << "...";
    std::cout << std::endl;
    
    // Run inference
    if (!RunInference(phonemeIds, outAudio)) {
        return false;
    }
    
    sampleRate = sampleRate_;
    
    return true;
}

bool PureOnnxTTS::TestRawIds(const std::vector<int64_t>& ids,
                             std::vector<float>& outAudio,
                             int& sampleRate) {
    if (!initialized_) return false;
    if (ids.empty()) return false;

    std::cout << "Running TestRawIds with " << ids.size() << " tokens" << std::endl;
    if (!RunInference(ids, outAudio)) return false;
    sampleRate = sampleRate_;
    return true;
}

void PureOnnxTTS::ComparePhonemeMapWithJson(const std::string& configPath) {
    std::unordered_map<std::string, int64_t> jsonMap;
    int64_t bos, eos, pad;
    if (!PhonemeMapLoader::LoadFromModelConfig(configPath, jsonMap, bos, eos, pad)) {
        std::cerr << "[PhonemeMapCheck] Failed to load phoneme_id_map from JSON." << std::endl;
        return;
    }
    std::cout << "[PhonemeMapCheck] Comparing loaded phonemeMapU32_ with model JSON phoneme_id_map..." << std::endl;
    int missing = 0, extra = 0, diff = 0;
    // Build reverse map for u32->utf8
    auto u32_to_utf8 = [](const std::u32string& u32) {
        std::string s;
        for (char32_t cp : u32) {
            if (cp < 0x80) s += (char)cp;
            else if (cp < 0x800) { s += (char)(0xC0 | (cp>>6)); s += (char)(0x80 | (cp&0x3F)); }
            else if (cp < 0x10000) { s += (char)(0xE0 | (cp>>12)); s += (char)(0x80 | ((cp>>6)&0x3F)); s += (char)(0x80 | (cp&0x3F)); }
        }
        return s;
    };
    // Check loaded map against JSON
    for (const auto& [k, v] : phonemeMapU32_) {
        std::string utf8 = u32_to_utf8(k);
        auto it = jsonMap.find(utf8);
        if (it == jsonMap.end()) {
            std::cout << "  [EXTRA] Loaded map has key not in JSON: '" << utf8 << "' (id=" << v << ")" << std::endl;
            extra++;
        } else if (it->second != v) {
            std::cout << "  [DIFF] Key '" << utf8 << "': loaded id=" << v << ", JSON id=" << it->second << std::endl;
            diff++;
        }
    }
    // Check JSON map for missing keys
    for (const auto& [k, v] : jsonMap) {
        std::u32string u32 = UTF8ToU32(k);
        if (phonemeMapU32_.find(u32) == phonemeMapU32_.end()) {
            std::cout << "  [MISSING] JSON key not in loaded map: '" << k << "' (id=" << v << ")" << std::endl;
            missing++;
        }
    }
    std::cout << "[PhonemeMapCheck] Done. Missing: " << missing << ", Extra: " << extra << ", Diff: " << diff << std::endl;
}

} // namespace LeanJVE
