#include "tts/piper_tts_engine.h"

// NOTE: This implementation requires ONNX Runtime
// For now, we use conditional compilation until ONNX Runtime is available
#ifdef JESTER_HAS_ONNX

#include <iostream>
#include <sstream>
#include <fstream>
#include <filesystem>
#include <algorithm>
#include <cmath>
#include <nlohmann/json.hpp>

#ifdef _WIN32
#define NOMINMAX  // Prevent Windows.h from defining min/max macros
#include <Windows.h>
#endif

namespace jester {

PiperTTSEngine::PiperTTSEngine() {
    std::cout << "[PiperTTS] Constructor called\n";
}

PiperTTSEngine::~PiperTTSEngine() {
    Shutdown();
}

bool PiperTTSEngine::Initialize(const std::string& model_dir) {
    try {
        std::cout << "[PiperTTS] Initializing with model directory: " << model_dir << "\n";
        
        // Create ONNX Runtime environment
        env_ = std::make_unique<Ort::Env>(ORT_LOGGING_LEVEL_WARNING, "Piper");
        
        std::cout << "[PiperTTS] ONNX Runtime environment created\n";
        std::cout << "[PiperTTS] Initialized successfully\n";
        return true;
    }
    catch (const std::exception& e) {
        std::cerr << "[PiperTTS] Initialization failed: " << e.what() << "\n";
        return false;
    }
}

void PiperTTSEngine::Shutdown() {
    std::cout << "[PiperTTS] Shutting down...\n";

    // Clear all loaded voices
    voices_.clear();

    // Reset ONNX Runtime environment
    env_.reset();

    std::cout << "[PiperTTS] Shutdown complete\n";
}

bool PiperTTSEngine::SetDefaultVoice(const std::string& voice_id) {
    default_voice_ = voice_id;
    std::cout << "[PiperTTS] Default voice set to: " << voice_id << "\n";
    return true;
}

TTSResult PiperTTSEngine::Synthesize(const TTSRequest& request) {
    TTSResult result;

    // Start timing
    auto start_time = std::chrono::high_resolution_clock::now();

    std::cout << "[PiperTTS] Synthesizing: \"" << request.text << "\"\n";

    try {
        // Step 1: Convert text to phonemes
        auto phonemes = TextToPhonemes(request.text);

        if (phonemes.empty()) {
            std::cerr << "[PiperTTS] Failed to convert text to phonemes\n";
            return result;
        }

        // Step 2: Select the appropriate voice model
        std::string voice_id = request.voice_id.empty() ? default_voice_ : request.voice_id;

        if (!voices_.contains(voice_id)) {
            std::cerr << "[PiperTTS] Voice not found: " << voice_id << "\n";
            return result;
        }

        const auto& voice = voices_.at(voice_id);

        // Step 3: Run inference through ONNX model
        auto audio_samples = PhonemesToAudio(phonemes, voice);

        // Step 4: Post-process if needed (TODO)
        result.audio_samples = audio_samples;
        result.sample_rate = voice.sample_rate;

    } catch (const std::exception& e) {
        std::cerr << "[PiperTTS] Synthesis error: " << e.what() << "\n";
    }

    result.generation_time = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::high_resolution_clock::now() - start_time
    );

    std::cout << "[PiperTTS] Synthesis complete in " 
              << result.generation_time.count() << "ms\n";

    return result;
}

bool PiperTTSEngine::LoadVoice(const std::string& voice_id, 
                               const std::string& voice_path) {
    try {
        std::cout << "[PiperTTS] Loading voice: " << voice_id 
                  << " from " << voice_path << "\n";

        // Check if file exists
        if (!std::filesystem::exists(voice_path)) {
            std::cerr << "[PiperTTS] Voice model file not found: " << voice_path << "\n";
            return false;
        }

        VoiceModel voice;
        voice.name = voice_id;

        // Step 1: Create ONNX session options
        Ort::SessionOptions session_options;
        session_options.SetIntraOpNumThreads(1);  // Single-threaded for stability
        session_options.SetGraphOptimizationLevel(
            GraphOptimizationLevel::ORT_ENABLE_ALL);

        std::cout << "[PiperTTS] Creating ONNX session...\n";

        // Step 2: Load ONNX model
        #ifdef _WIN32
            // Windows requires wide string path
            std::wstring wide_path = ConvertToWideString(voice_path);
            voice.session = std::make_unique<Ort::Session>(
                *env_, wide_path.c_str(), session_options);
        #else
            // Linux/Mac use regular string
            voice.session = std::make_unique<Ort::Session>(
                *env_, voice_path.c_str(), session_options);
        #endif

        std::cout << "[PiperTTS] ONNX session created successfully\n";

        // Step 3: Verify model loaded
        size_t num_inputs = voice.session->GetInputCount();
        size_t num_outputs = voice.session->GetOutputCount();

        std::cout << "[PiperTTS] Model has " << num_inputs << " input(s) and " 
                  << num_outputs << " output(s)\n";

        if (num_inputs == 0 || num_outputs == 0) {
            std::cerr << "[PiperTTS] Invalid model: no inputs or outputs\n";
            return false;
        }

        // Step 4: Store input/output names
        Ort::AllocatorWithDefaultOptions allocator;

        // Store all input names
        for (size_t i = 0; i < num_inputs; ++i) {
            Ort::AllocatedStringPtr name_ptr = voice.session->GetInputNameAllocated(i, allocator);
            std::string name = name_ptr.get();
            voice.all_input_names.push_back(name);
            if (i == 0) {
                voice.input_name = name;
            }
        }

        // Store all output names
        for (size_t i = 0; i < num_outputs; ++i) {
            Ort::AllocatedStringPtr name_ptr = voice.session->GetOutputNameAllocated(i, allocator);
            std::string name = name_ptr.get();
            voice.all_output_names.push_back(name);
            if (i == 0) {
                voice.output_name = name;
            }
        }

        std::cout << "[PiperTTS] Input names: ";
        for (const auto& name : voice.all_input_names) {
            std::cout << name << " ";
        }
        std::cout << "\n";

        std::cout << "[PiperTTS] Output names: ";
        for (const auto& name : voice.all_output_names) {
            std::cout << name << " ";
        }
        std::cout << "\n";

        // Step 5: Load voice configuration file
        std::string config_path = voice_path + ".json";
        if (!LoadVoiceConfig(config_path, voice)) {
            std::cerr << "[PiperTTS] Warning: Failed to load config, using defaults\n";
            // Continue anyway - config is optional, we have defaults
        }

        // Step 6: Mark as loaded and store
        voice.loaded = true;
        voices_[voice_id] = std::move(voice);

        std::cout << "[PiperTTS] Voice '" << voice_id << "' loaded successfully\n";
        return true;

    } catch (const Ort::Exception& e) {
        std::cerr << "[PiperTTS] ONNX Runtime error: " << e.what() << "\n";
        return false;
    } catch (const std::exception& e) {
        std::cerr << "[PiperTTS] Failed to load voice '" << voice_id 
                  << "': " << e.what() << "\n";
        return false;
    }
}

std::vector<std::string> PiperTTSEngine::GetAvailableVoices() const {
    std::vector<std::string> voices;
    voices.reserve(voices_.size());
    
    for (const auto& [id, model] : voices_) {
        if (model.loaded) {
            voices.push_back(id);
        }
    }
    
    if (voices.empty()) {
        std::cout << "[PiperTTS] No voices currently loaded\n";
    } else {
        std::cout << "[PiperTTS] Available voices: ";
        for (size_t i = 0; i < voices.size(); ++i) {
            std::cout << voices[i];
            if (i < voices.size() - 1) std::cout << ", ";
        }
        std::cout << "\n";
    }
    
    return voices;
}

std::vector<float> PiperTTSEngine::TextToPhonemes(const std::string& text) {
    std::cout << "[PiperTTS] Converting text to phonemes: \"" << text << "\"\n";

    // Get default voice (or use the one specified in request)
    if (voices_.empty()) {
        std::cerr << "[PiperTTS] No voices loaded\n";
        return std::vector<float>();
    }

    // Use default voice or first available
    const VoiceModel* voice = nullptr;
    if (!default_voice_.empty() && voices_.contains(default_voice_)) {
        voice = &voices_.at(default_voice_);
    } else {
        voice = &voices_.begin()->second;
    }

    // Step 1: Normalize text
    std::string normalized = NormalizeText(text);
    std::cout << "[PiperTTS] Normalized: \"" << normalized << "\"\n";

    // Step 2: Convert to phoneme string
    std::string phoneme_str = TextToPhonemeString(normalized, *voice);
    std::cout << "[PiperTTS] Phonemes: \"" << phoneme_str << "\"\n";

    // Step 3: Convert phoneme string to IDs
    std::vector<int64_t> phoneme_ids = PhonemeStringToIDs(phoneme_str, *voice);
    std::cout << "[PiperTTS] Phoneme IDs: " << phoneme_ids.size() << " tokens\n";

    // Convert int64 to float (for compatibility with current interface)
    std::vector<float> result(phoneme_ids.begin(), phoneme_ids.end());

    return result;
}

std::vector<float> PiperTTSEngine::PhonemesToAudio(
    const std::vector<float>& phonemes,
    const VoiceModel& voice) {

    std::cout << "[PiperTTS] Converting " << phonemes.size() 
              << " phonemes to audio\n";

    try {
        // Step 1: Convert float phonemes to int64 (they're stored as float for compatibility)
        std::vector<int64_t> phoneme_ids;
        phoneme_ids.reserve(phonemes.size());
        for (float f : phonemes) {
            phoneme_ids.push_back(static_cast<int64_t>(f));
        }

        std::cout << "[PiperTTS] Phoneme IDs: ";
        for (size_t i = 0; i < std::min(size_t(10), phoneme_ids.size()); ++i) {
            std::cout << phoneme_ids[i] << " ";
        }
        if (phoneme_ids.size() > 10) std::cout << "...";
        std::cout << "\n";

        // Step 2: Get model input/output info
        Ort::AllocatorWithDefaultOptions allocator;
        size_t num_inputs = voice.session->GetInputCount();
        size_t num_outputs = voice.session->GetOutputCount();

        std::cout << "[PiperTTS] Model requires " << num_inputs << " input(s)\n";

        // Step 3: Prepare all required inputs
        std::vector<const char*> input_names_ptrs;
        std::vector<Ort::Value> input_tensors;

        // Storage for input data (must stay alive during inference!)
        std::vector<int64_t> input_lengths_data;
        std::vector<float> scales_data;

        Ort::MemoryInfo memory_info = Ort::MemoryInfo::CreateCpu(
            OrtArenaAllocator, OrtMemTypeDefault);

        for (size_t i = 0; i < num_inputs; ++i) {
            const std::string& input_name = voice.all_input_names[i];
            input_names_ptrs.push_back(input_name.c_str());

            std::cout << "[PiperTTS] Preparing input " << i << ": " << input_name;

            // Get input shape info
            Ort::TypeInfo type_info = voice.session->GetInputTypeInfo(i);
            auto tensor_info = type_info.GetTensorTypeAndShapeInfo();
            auto shape = tensor_info.GetShape();

            std::cout << " [";
            for (size_t j = 0; j < shape.size(); ++j) {
                std::cout << shape[j];
                if (j < shape.size() - 1) std::cout << ", ";
            }
            std::cout << "]\n";

            if (i == 0) {
                // First input: phoneme IDs (int64)
                std::vector<int64_t> input_shape = {1, static_cast<int64_t>(phoneme_ids.size())};
                input_tensors.push_back(Ort::Value::CreateTensor<int64_t>(
                    memory_info,
                    phoneme_ids.data(),
                    phoneme_ids.size(),
                    input_shape.data(),
                    input_shape.size()
                ));
            } else if (i == 1) {
                // Second input: input_lengths (int64) - length of phoneme sequence
                input_lengths_data = {static_cast<int64_t>(phoneme_ids.size())};
                std::vector<int64_t> lengths_shape = {1};
                input_tensors.push_back(Ort::Value::CreateTensor<int64_t>(
                    memory_info,
                    input_lengths_data.data(),
                    input_lengths_data.size(),
                    lengths_shape.data(),
                    lengths_shape.size()
                ));
            } else if (i == 2) {
                // Third input: scales (float) - [noise_scale, length_scale, noise_w]
                scales_data = {voice.noise_scale, voice.length_scale, voice.noise_w};
                std::vector<int64_t> scales_shape = {3};
                input_tensors.push_back(Ort::Value::CreateTensor<float>(
                    memory_info,
                    scales_data.data(),
                    scales_data.size(),
                    scales_shape.data(),
                    scales_shape.size()
                ));
            }
        }

        // Step 4: Prepare output names
        std::vector<const char*> output_names_ptrs;
        for (size_t i = 0; i < std::min(num_outputs, size_t(1)); ++i) {
            output_names_ptrs.push_back(voice.all_output_names[i].c_str());
            std::cout << "[PiperTTS] Output " << i << ": " << voice.all_output_names[i] << "\n";
        }

        // Step 5: Run inference
        std::cout << "[PiperTTS] Running ONNX inference with " << input_tensors.size() << " inputs...\n";

        auto output_tensors = voice.session->Run(
            Ort::RunOptions{nullptr},
            input_names_ptrs.data(),
            input_tensors.data(),
            input_tensors.size(),
            output_names_ptrs.data(),
            output_names_ptrs.size()
        );

        std::cout << "[PiperTTS] Inference complete, extracting audio...\n";

        // Step 6: Extract output tensor
        float* output_data = output_tensors[0].GetTensorMutableData<float>();
        auto output_shape = output_tensors[0].GetTensorTypeAndShapeInfo().GetShape();

        std::cout << "[PiperTTS] Output shape: [";
        for (size_t i = 0; i < output_shape.size(); ++i) {
            std::cout << output_shape[i];
            if (i < output_shape.size() - 1) std::cout << ", ";
        }
        std::cout << "]\n";

        size_t output_size = 1;
        for (auto dim : output_shape) {
            output_size *= dim;
        }

        std::cout << "[PiperTTS] Total audio samples: " << output_size << "\n";

        // Step 7: Copy to vector
        std::vector<float> audio_samples(output_data, output_data + output_size);

        // Step 8: Basic post-processing
        if (!audio_samples.empty()) {
            float max_val = *std::max_element(audio_samples.begin(), audio_samples.end());
            float min_val = *std::min_element(audio_samples.begin(), audio_samples.end());
            float abs_max = std::max(std::abs(max_val), std::abs(min_val));

            std::cout << "[PiperTTS] Audio range: [" << min_val << ", " << max_val << "]\n";

            if (abs_max > 1.0f) {
                std::cout << "[PiperTTS] Normalizing audio (peak: " << abs_max << ")\n";
                for (float& sample : audio_samples) {
                    sample /= abs_max;
                }
            }
        }

        std::cout << "[PiperTTS] Audio generation successful!\n";
        return audio_samples;

    } catch (const Ort::Exception& e) {
        std::cerr << "[PiperTTS] ONNX Runtime error during inference: " << e.what() << "\n";
        return std::vector<float>();
    } catch (const std::exception& e) {
        std::cerr << "[PiperTTS] Error during audio generation: " << e.what() << "\n";
        return std::vector<float>();
    }
}

// Helper: Convert string to wide string (Windows)
std::wstring PiperTTSEngine::ConvertToWideString(const std::string& str) {
    if (str.empty()) return std::wstring();

    #ifdef _WIN32
    int size_needed = MultiByteToWideChar(CP_UTF8, 0, str.c_str(), 
                                          static_cast<int>(str.size()), nullptr, 0);
    std::wstring wstr(size_needed, 0);
    MultiByteToWideChar(CP_UTF8, 0, str.c_str(), 
                       static_cast<int>(str.size()), &wstr[0], size_needed);
    return wstr;
    #else
    return std::wstring(str.begin(), str.end());
    #endif
}

// Helper: Convert to lowercase
std::string PiperTTSEngine::ToLowercase(const std::string& text) {
    std::string result = text;
    std::transform(result.begin(), result.end(), result.begin(),
                   [](unsigned char c) { return std::tolower(c); });
    return result;
}

// Helper: Remove extra whitespace
std::string PiperTTSEngine::RemoveExtraWhitespace(const std::string& text) {
    std::string result;
    bool last_was_space = true;

    for (char c : text) {
        if (std::isspace(c)) {
            if (!last_was_space) {
                result += ' ';
                last_was_space = true;
            }
        } else {
            result += c;
            last_was_space = false;
        }
    }

    // Trim trailing space
    if (!result.empty() && result.back() == ' ') {
        result.pop_back();
    }

    return result;
}

// Helper: Expand numbers (basic implementation)
std::string PiperTTSEngine::ExpandNumbers(const std::string& text) {
    std::string result = text;

    // Simple replacements for common patterns
    // This is a basic implementation - a full version would be much more complex
    static const std::map<std::string, std::string> number_map = {
        {"0", "zero"}, {"1", "one"}, {"2", "two"}, {"3", "three"},
        {"4", "four"}, {"5", "five"}, {"6", "six"}, {"7", "seven"},
        {"8", "eight"}, {"9", "nine"}, {"10", "ten"}
    };

    // Replace isolated single digits
    for (const auto& [digit, word] : number_map) {
        std::string pattern = " " + digit + " ";
        std::string replacement = " " + word + " ";
        size_t pos = 0;
        while ((pos = result.find(pattern, pos)) != std::string::npos) {
            result.replace(pos, pattern.length(), replacement);
            pos += replacement.length();
        }
    }

    return result;
}

// Helper: Expand abbreviations
std::string PiperTTSEngine::ExpandAbbreviations(const std::string& text) {
    std::string result = text;

    // Common abbreviations
    static const std::map<std::string, std::string> abbrev_map = {
        {"dr.", "doctor"}, {"mr.", "mister"}, {"mrs.", "misses"},
        {"ms.", "miss"}, {"prof.", "professor"}, {"sr.", "senior"},
        {"jr.", "junior"}, {"st.", "saint"}, {"ave.", "avenue"},
        {"rd.", "road"}, {"blvd.", "boulevard"}, {"dept.", "department"}
    };

    for (const auto& [abbrev, expansion] : abbrev_map) {
        size_t pos = 0;
        while ((pos = result.find(abbrev, pos)) != std::string::npos) {
            result.replace(pos, abbrev.length(), expansion);
            pos += expansion.length();
        }
    }

    return result;
}

// Helper: Normalize text
std::string PiperTTSEngine::NormalizeText(const std::string& text) {
    std::string result = text;

    // 1. Convert to lowercase
    result = ToLowercase(result);

    // 2. Expand abbreviations
    result = ExpandAbbreviations(result);

    // 3. Expand numbers
    result = ExpandNumbers(result);

    // 4. Remove extra whitespace
    result = RemoveExtraWhitespace(result);

    return result;
}

// Helper: Split text into words
std::vector<std::string> PiperTTSEngine::SplitWords(const std::string& text) {
    std::vector<std::string> words;
    std::string word;

    for (char c : text) {
        if (std::isspace(c) || std::ispunct(c)) {
            if (!word.empty()) {
                words.push_back(word);
                word.clear();
            }
        } else {
            word += c;
        }
    }

    if (!word.empty()) {
        words.push_back(word);
    }

    return words;
}

// Helper: Convert word to phonemes (simple English rules)
std::string PiperTTSEngine::WordToPhonemes(const std::string& word) {
    if (word.empty()) return "";

    // Simple English word dictionary using eSpeak-like phonemes
    // This is a VERY basic dictionary - real solution needs eSpeak-ng
    static const std::map<std::string, std::string> word_dict = {
        // Common words
        {"hello", "h @ l oU"},
        {"world", "w 3 l d"},
        {"this", "D I s"},
        {"is", "I z"},
        {"a", "eI"},
        {"test", "t E s t"},
        {"of", "V v"},
        {"the", "D @"},
        {"piper", "p aI p 3"},
        {"text", "t E k s t"},
        {"to", "t u"},
        {"speech", "s p i tS"},
        {"system", "s I s t @ m"},
        {"and", "@ n d"},
        {"for", "f O r"},
        {"with", "w I T"},
        {"that", "D @ t"},
        {"you", "j u"},
        {"are", "A r"},
        {"how", "h aU"},
        {"what", "w V t"},
        {"where", "w E r"},
        {"when", "w E n"},
        {"who", "h u"},
        {"why", "w aI"},
        {"can", "k @ n"},
        {"will", "w I l"},
        {"have", "h @ v"},
        {"has", "h @ z"},
        {"had", "h @ d"},
        {"do", "d u"},
        {"does", "d V z"},
        {"did", "d I d"},
        {"say", "s eI"},
        {"said", "s E d"},
        {"go", "g oU"},
        {"get", "g E t"},
        {"make", "m eI k"},
        {"know", "n oU"},
        {"think", "T I N k"},
        {"take", "t eI k"},
        {"see", "s i"},
        {"come", "k V m"},
        {"want", "w V n t"},
        {"use", "j u z"},
        {"find", "f aI n d"},
        {"give", "g I v"},
        {"tell", "t E l"},
        {"work", "w 3 k"},
        {"call", "k O l"},
        {"try", "t r aI"},
        {"ask", "@ s k"},
        {"need", "n i d"},
        {"feel", "f i l"},
        {"become", "b I k V m"},
        {"leave", "l i v"},
        {"put", "p U t"}
    };

    // Check dictionary first
    auto it = word_dict.find(word);
    if (it != word_dict.end()) {
        return it->second + " ";
    }

    // Fallback: simple letter-by-letter using basic ASCII phonemes
    // This won't sound good but is better than Unicode IPA
    std::string phonemes;
    for (char c : word) {
        // Use simple ASCII that exists in phoneme map
        phonemes += c;
        phonemes += " ";
    }

    return phonemes;
}

// Helper: Convert text to phoneme string
std::string PiperTTSEngine::TextToPhonemeString(const std::string& text, 
                                                 const VoiceModel& /* voice */) {
    std::vector<std::string> words = SplitWords(text);
    std::string phoneme_str;

    for (size_t i = 0; i < words.size(); ++i) {
        phoneme_str += WordToPhonemes(words[i]);

        // Add space between words
        if (i < words.size() - 1) {
            phoneme_str += "  ";  // Double space for word boundary
        }
    }

    return phoneme_str;
}

// Helper: Convert phoneme string to IDs
std::vector<int64_t> PiperTTSEngine::PhonemeStringToIDs(
    const std::string& phoneme_str,
    const VoiceModel& voice) {

    std::vector<int64_t> ids;

    // Add BOS (beginning of sentence)
    ids.push_back(voice.bos_id);

    // Split phoneme string by spaces
    std::istringstream iss(phoneme_str);
    std::string phoneme;

    while (iss >> phoneme) {
        if (phoneme.empty()) continue;

        // Check if we have this phoneme in our map
        if (voice.phoneme_to_id.contains(phoneme)) {
            ids.push_back(voice.phoneme_to_id.at(phoneme));
        } else {
            // Unknown phoneme - try to find closest match or use padding
            std::cout << "[PiperTTS] Warning: Unknown phoneme '" << phoneme 
                     << "', using pad_id\n";
            ids.push_back(voice.pad_id);
        }
    }

    // Add EOS (end of sentence)
    ids.push_back(voice.eos_id);

    return ids;
}

// Helper: Load voice configuration from JSON file
bool PiperTTSEngine::LoadVoiceConfig(const std::string& config_path, VoiceModel& voice) {
    try {
        std::cout << "[PiperTTS] Loading config from: " << config_path << "\n";

        // Read JSON file
        std::ifstream config_file(config_path);
        if (!config_file.is_open()) {
            std::cerr << "[PiperTTS] Failed to open config file: " << config_path << "\n";
            return false;
        }

        nlohmann::json config;
        config_file >> config;

        // Extract sample rate
        if (config.contains("audio") && config["audio"].contains("sample_rate")) {
            voice.sample_rate = config["audio"]["sample_rate"];
            std::cout << "[PiperTTS] Sample rate: " << voice.sample_rate << "\n";
        }

        // Extract inference parameters
        if (config.contains("inference")) {
            auto& inference = config["inference"];
            if (inference.contains("noise_scale")) {
                voice.noise_scale = inference["noise_scale"];
            }
            if (inference.contains("length_scale")) {
                voice.length_scale = inference["length_scale"];
            }
            if (inference.contains("noise_w")) {
                voice.noise_w = inference["noise_w"];
            }
            std::cout << "[PiperTTS] Inference params: noise_scale=" << voice.noise_scale
                     << ", length_scale=" << voice.length_scale
                     << ", noise_w=" << voice.noise_w << "\n";
        }

        // Extract phoneme ID map
        if (config.contains("phoneme_id_map")) {
            auto& phoneme_map = config["phoneme_id_map"];
            for (auto& [phoneme, id] : phoneme_map.items()) {
                int64_t phoneme_id;

                // Handle both array format [0] and direct value 0
                if (id.is_array() && !id.empty()) {
                    phoneme_id = id[0].get<int64_t>();
                } else if (id.is_number()) {
                    phoneme_id = id.get<int64_t>();
                } else {
                    std::cerr << "[PiperTTS] Warning: Invalid phoneme ID format for '" 
                             << phoneme << "'\n";
                    continue;
                }

                voice.phoneme_to_id[phoneme] = phoneme_id;
                voice.id_to_phoneme[phoneme_id] = phoneme;

                // Identify special phonemes
                if (phoneme == "_") voice.pad_id = phoneme_id;
                else if (phoneme == "^") voice.bos_id = phoneme_id;
                else if (phoneme == "$") voice.eos_id = phoneme_id;
                else if (phoneme == " ") voice.space_id = phoneme_id;
            }
            std::cout << "[PiperTTS] Loaded " << voice.phoneme_to_id.size() 
                     << " phoneme mappings\n";
            std::cout << "[PiperTTS] Special IDs: pad=" << voice.pad_id
                     << ", bos=" << voice.bos_id
                     << ", eos=" << voice.eos_id
                     << ", space=" << voice.space_id << "\n";
        } else {
            std::cerr << "[PiperTTS] Warning: No phoneme_id_map found in config\n";
        }

        return true;

    } catch (const std::exception& e) {
        std::cerr << "[PiperTTS] Error loading config: " << e.what() << "\n";
        return false;
    }
}

} // namespace jester

#else // !JESTER_HAS_ONNX

// Provide stub implementation when ONNX is not available
namespace jester {
    // Empty - PiperTTSEngine won't be available without ONNX Runtime
}

#endif // JESTER_HAS_ONNX
