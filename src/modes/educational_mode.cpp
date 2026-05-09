#include "modes/educational_mode.h"
#include <nlohmann/json.hpp>
#include <fstream>
#include <filesystem>
#include <iostream>

using json = nlohmann::json;
namespace fs = std::filesystem;

namespace disco {

bool EducationalMode::LoadDirectory(const std::string& dirPath) {
    std::error_code ec;
    if (!fs::exists(dirPath, ec) || !fs::is_directory(dirPath, ec)) {
        std::cerr << "[EducationalMode] Directory not found: " << dirPath << "\n";
        return false;
    }

    int loaded = 0;
    for (const auto& entry : fs::directory_iterator(dirPath, ec)) {
        if (ec) break;
        if (entry.path().extension() == ".json") {
            if (LoadFile(entry.path().string())) {
                ++loaded;
            }
        }
    }

    std::cout << "[EducationalMode] Loaded " << loaded
              << " lessons from " << dirPath << "\n";
    return loaded > 0;
}

bool EducationalMode::LoadFile(const std::string& path) {
    std::ifstream f(path);
    if (!f.is_open()) {
        std::cerr << "[EducationalMode] Cannot open: " << path << "\n";
        return false;
    }

    try {
        json j = json::parse(f);
        Lesson lesson;
        lesson.id    = j.at("id").get<std::string>();
        lesson.title = j.value("title", lesson.id);
        for (auto& step : j.at("steps")) {
            lesson.steps.push_back(step.get<std::string>());
        }
        if (lesson.steps.empty()) {
            std::cerr << "[EducationalMode] Lesson '" << lesson.id
                      << "' has no steps — skipped.\n";
            return false;
        }
        lessons_.push_back(std::move(lesson));
        return true;
    }
    catch (const std::exception& ex) {
        std::cerr << "[EducationalMode] Parse error in " << path
                  << ": " << ex.what() << "\n";
        return false;
    }
}

std::string EducationalMode::StartLesson(const std::string& lessonId) {
    const Lesson* lesson = FindLesson(lessonId);
    if (!lesson) {
        std::cerr << "[EducationalMode] Lesson not found: " << lessonId << "\n";
        return "";
    }

    currentLesson_ = lesson;
    currentStep_   = 0;
    state_         = State::Active;

    std::cout << "[EducationalMode] Starting lesson: " << lesson->title << "\n";

    // Announce the lesson title and deliver the first step
    std::string intro = "Lesson: " + lesson->title + ". Step one. "
                        + lesson->steps[0];
    currentStep_ = 1; // already delivered step 0
    return intro;
}

std::string EducationalMode::NextStep() {
    if (state_ != State::Active || !currentLesson_) {
        return "";
    }

    if (currentStep_ >= currentLesson_->steps.size()) {
        // Lesson complete
        std::cout << "[EducationalMode] Lesson complete: "
                  << currentLesson_->title << "\n";
        state_         = State::Idle;
        currentLesson_ = nullptr;
        return "Lesson complete.";
    }

    std::string text = "Step " + std::to_string(currentStep_ + 1) + ". "
                       + currentLesson_->steps[currentStep_];
    ++currentStep_;
    return text;
}

void EducationalMode::Reset() {
    state_         = State::Idle;
    currentLesson_ = nullptr;
    currentStep_   = 0;
}

std::string EducationalMode::GetCurrentTitle() const {
    return currentLesson_ ? currentLesson_->title : "";
}

const EducationalMode::Lesson* EducationalMode::FindLesson(const std::string& id) const {
    for (const auto& lesson : lessons_) {
        if (lesson.id == id) return &lesson;
    }
    return nullptr;
}

} // namespace disco
