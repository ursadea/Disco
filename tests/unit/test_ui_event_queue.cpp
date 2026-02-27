#include <gtest/gtest.h>
#include "ui/ui_event_queue.h"
#include "ui/disco_ui_state.h"

using namespace disco;

TEST(UIEventFactoryTest, TranscriptUpdateFormatsText) {
    auto ev = UIEvent::TranscriptUpdate("You", "gear down");
    EXPECT_EQ(ev.type, UIEventType::TRANSCRIPT_UPDATE);
    EXPECT_EQ(ev.text, "[You] gear down");
}

TEST(UIEventFactoryTest, TTSStateUpdateSetsSpeaking) {
    auto ev = UIEvent::TTSStateUpdate(true);
    EXPECT_EQ(ev.type, UIEventType::TTS_STATE_UPDATE);
    EXPECT_TRUE(ev.speaking);
}

TEST(UIEventFactoryTest, ChecklistStateChangeCarriesPayload) {
    auto state = std::make_shared<ChecklistUIState>();
    state->name = "landing";
    state->currentIndex = 2;

    auto ev = UIEvent::ChecklistStateChange(state);
    EXPECT_EQ(ev.type, UIEventType::CHECKLIST_UPDATE);
    ASSERT_TRUE(ev.checklistState);
    EXPECT_EQ(ev.checklistState->name, "landing");
    EXPECT_EQ(ev.checklistState->currentIndex, 2);
}
