#pragma once
#include <string>
#include <vector>
#include <memory>

namespace disco {

// =============================================================================
//  EducationalMode  — Mode 4
//
//  Delivers step-by-step instructional content in response to "how do I X"
//  queries.  Content is loaded from JSON files in data/educational/.
//
//  State machine:
//    Idle  →  StartLesson(id)  →  Active  (steps being delivered)
//    Active → NextStep()                 (advance; returns "" when done)
//    Active → Reset()          →  Idle
// =============================================================================
class EducationalMode {
public:
    struct Lesson {
        std::string              id;
        std::string              title;
        std::vector<std::string> steps;
    };

    enum class State { Idle, Active };

    EducationalMode() = default;

    // Load all lessons from a directory (data/educational/*.json).
    // Safe to call multiple times; each call appends to the loaded set.
    bool LoadDirectory(const std::string& dirPath);

    // Load a single lesson JSON file.
    bool LoadFile(const std::string& path);

    // Start a named lesson.  Returns the text of the first step, or "" on error.
    std::string StartLesson(const std::string& lessonId);

    // Advance to the next step.  Returns step text, or "" when the lesson is done.
    std::string NextStep();

    // Current state
    State GetState() const { return state_; }
    bool  IsActive() const { return state_ == State::Active; }

    // Reset to idle (no active lesson).
    void Reset();

    // Title of the current lesson, or "" if idle.
    std::string GetCurrentTitle() const;

private:
    const Lesson* FindLesson(const std::string& id) const;

    std::vector<Lesson> lessons_;
    const Lesson*       currentLesson_ = nullptr;
    size_t              currentStep_   = 0;
    State               state_         = State::Idle;
};

} // namespace disco
