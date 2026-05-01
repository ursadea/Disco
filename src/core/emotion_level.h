#pragma once

namespace disco {

// Emotional register for TTS output.
// Maps to Sherpa-ONNX VITS speed multipliers applied at synthesis time:
//   CALM   → 0.85× (slower, more measured — emergency/careful speech)
//   NORMAL → 1.00× (baseline)
//   URGENT → 1.20× (faster, more tense — combat/time-critical)
enum class EmotionLevel {
    CALM,
    NORMAL,
    URGENT
};

} // namespace disco
