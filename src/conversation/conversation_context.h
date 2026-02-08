#pragma once

#include <string>
#include <deque>
#include <mutex>
#include <vector>
#include <utility>

namespace jester {

class ConversationContext {
public:
    // Mode tracking
    void SetActiveMode(const std::string& mode);
    std::string GetActiveMode() const;
    
    // Turn-taking
    enum class Speaker {
        PILOT,
        CREW,
        NONE
    };
    
    void SetCurrentSpeaker(Speaker speaker);
    Speaker GetCurrentSpeaker() const;
    
    // Awaiting responses
    void SetAwaitingConfirmation(bool waiting, const std::string& for_what = "");
    bool IsAwaitingConfirmation() const;
    std::string GetConfirmationSubject() const;
    
    // Checklist state
    void SetCurrentChecklistItem(const std::string& item_id);
    std::string GetCurrentChecklistItem() const;
    
    // Question context (for multi-turn dialogues)
    void SetPendingQuestion(const std::string& question);
    std::string GetPendingQuestion() const;
    void ClearPendingQuestion();
    
    // History (for debugging, logging)
    void RecordUtterance(Speaker speaker, const std::string& text);
    std::vector<std::pair<Speaker, std::string>> GetRecentHistory(int count = 5) const;
    
    // Last command tracking (for corrections)
    void SetLastCommand(const std::string& command);
    std::string GetLastCommand() const;
    
    // Reset
    void Clear();
    
private:
    std::string active_mode_;
    Speaker current_speaker_;
    
    bool awaiting_confirmation_;
    std::string confirmation_subject_;
    
    std::string current_checklist_item_;
    std::string pending_question_;
    std::string last_command_;
    
    std::deque<std::pair<Speaker, std::string>> history_;
    mutable std::mutex mutex_;
};

// Helper functions
const char* SpeakerToString(ConversationContext::Speaker speaker);

} // namespace jester
