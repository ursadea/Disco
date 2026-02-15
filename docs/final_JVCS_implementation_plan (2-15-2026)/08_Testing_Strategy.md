# 08: Testing Strategy and Implementation
## Comprehensive Testing Approach

**Document:** 08 of 09  
**Phase:** Throughout (All phases)  
**Estimated Time:** Ongoing  
**Prerequisites:** Components implemented

---

## 🎯 Goals

- ✅ Establish unit testing framework
- ✅ Implement integration tests
- ✅ Create functional test suites
- ✅ Define performance benchmarks
- ✅ Setup continuous testing

---

## 📋 Testing Pyramid

```
         /\
        /  \    End-to-End (Manual)
       /    \  
      /------\  Integration Tests (Automated)
     /        \
    /          \ Unit Tests (Automated)
   /____________\
```

---

## 🧪 Unit Testing

### Framework Setup

**Install Google Test:**

**CMakeLists.txt additions:**

```cmake
include(FetchContent)

FetchContent_Declare(
  googletest
  GIT_REPOSITORY https://github.com/google/googletest.git
  GIT_TAG release-1.12.1
)

FetchContent_MakeAvailable(googletest)

enable_testing()

# Test target
add_executable(jester_tests
    tests/unit/test_phonemizer.cpp
    tests/unit/test_pattern_matcher.cpp
    tests/unit/test_intent_resolver.cpp
    tests/unit/test_sequence_engine.cpp
    tests/unit/test_aircraft_module.cpp
)

target_link_libraries(jester_tests
    gtest_main
    jester_lib
    lean_jve
)

include(GoogleTest)
gtest_discover_tests(jester_tests)
```

---

### Test Examples

#### Test Phonemizer

**File: `tests/unit/test_phonemizer.cpp`**

```cpp
#include <gtest/gtest.h>
#include "lean_jve/phonemizer.h"

using namespace LeanJVE;

class PhonemizerTest : public ::testing::Test {
protected:
    Phonemizer phonemizer_;
};

TEST_F(PhonemizerTest, SimpleWord) {
    auto ids = phonemizer_.TextToPhonemeIds("gear");
    
    EXPECT_GT(ids.size(), 0);
    EXPECT_EQ(ids.front(), phonemizer_.GetBosId());
    EXPECT_EQ(ids.back(), phonemizer_.GetEosId());
}

TEST_F(PhonemizerTest, MultipleWords) {
    auto ids = phonemizer_.TextToPhonemeIds("gear down");
    
    // Should have BOS, phonemes, pause, phonemes, EOS
    EXPECT_GT(ids.size(), 5);
}

TEST_F(PhonemizerTest, EmptyInput) {
    auto ids = phonemizer_.TextToPhonemeIds("");
    
    // Should still have BOS and EOS
    EXPECT_EQ(ids.size(), 2);
}
```

#### Test Pattern Matcher

**File: `tests/unit/test_pattern_matcher.cpp`**

```cpp
#include <gtest/gtest.h>
#include "jester/conversation/pattern_matcher.h"

using namespace Jester;

class PatternMatcherTest : public ::testing::Test {
protected:
    PatternMatcher matcher_;
    
    void SetUp() override {
        // Add test patterns
        matcher_.AddPattern("gear_down", "gear down", {});
        matcher_.AddPattern("gear_up", "gear up", {});
        matcher_.AddPattern("gear_any", "(lower|raise) (?:the )?gear", {});
    }
};

TEST_F(PatternMatcherTest, ExactMatch) {
    auto matches = matcher_.MatchText("gear down");
    
    ASSERT_EQ(matches.size(), 1);
    EXPECT_EQ(matches[0].patternId, "gear_down");
    EXPECT_GT(matches[0].confidence, 0.9f);
}

TEST_F(PatternMatcherTest, RegexMatch) {
    auto matches = matcher_.MatchText("lower the gear");
    
    ASSERT_EQ(matches.size(), 1);
    EXPECT_EQ(matches[0].patternId, "gear_any");
}

TEST_F(PatternMatcherTest, NoMatch) {
    auto matches = matcher_.MatchText("fire missile");
    
    EXPECT_EQ(matches.size(), 0);
}

TEST_F(PatternMatcherTest, FuzzyMatch) {
    auto matches = matcher_.MatchText("geer down");  // Typo
    
    // Should still match with lower confidence
    ASSERT_GT(matches.size(), 0);
    EXPECT_LT(matches[0].confidence, 0.9f);
}
```

#### Test Sequence Engine

**File: `tests/unit/test_sequence_engine.cpp`**

```cpp
#include <gtest/gtest.h>
#include "jester/sequencing/sequence_engine.h"

using namespace Jester;

class SequenceEngineTest : public ::testing::Test {
protected:
    SequenceEngine engine_;
    MockDCSManager mockDCS_;
    
    void SetUp() override {
        engine_.SetDCSManager(&mockDCS_);
    }
};

TEST_F(SequenceEngineTest, LoadSequence) {
    EXPECT_TRUE(engine_.LoadSequence("data/sequences/test_sequence.json"));
}

TEST_F(SequenceEngineTest, ExecuteSequence) {
    engine_.LoadSequence("data/sequences/test_sequence.json");
    engine_.Execute("test_sequence");
    
    EXPECT_TRUE(engine_.IsExecuting());
}

TEST_F(SequenceEngineTest, PauseResume) {
    engine_.LoadSequence("data/sequences/test_sequence.json");
    engine_.Execute("test_sequence");
    
    engine_.Pause();
    EXPECT_FALSE(engine_.IsExecuting());
    
    engine_.Resume();
    EXPECT_TRUE(engine_.IsExecuting());
}

TEST_F(SequenceEngineTest, Abort) {
    engine_.LoadSequence("data/sequences/test_sequence.json");
    engine_.Execute("test_sequence");
    
    engine_.Abort();
    EXPECT_FALSE(engine_.IsExecuting());
    EXPECT_EQ(engine_.GetProgress(), 0.0f);
}
```

---

## 🔗 Integration Testing

### Test End-to-End Flow

**File: `tests/integration/test_voice_to_dcs.cpp`**

```cpp
#include <gtest/gtest.h>
#include "jester/core/application.h"
#include "lean_jve/lean_voice_engine.h"

class VoiceToDCSIntegrationTest : public ::testing::Test {
protected:
    std::unique_ptr<Jester::Application> app_;
    MockDCSConnection mockDCS_;
    
    void SetUp() override {
        app_ = std::make_unique<Jester::Application>();
        app_->Initialize();
        app_->SetDCSConnection(&mockDCS_);
    }
};

TEST_F(VoiceToDCSIntegrationTest, GearDownCommand) {
    // Simulate voice input
    std::string transcript = "gear down";
    
    // Process through system
    app_->ProcessTranscript(transcript);
    
    // Verify DCS-BIOS command sent
    EXPECT_TRUE(mockDCS_.WasControlSent("GEAR_LEVER"));
    EXPECT_EQ(mockDCS_.GetLastPosition(), "DOWN");
}

TEST_F(VoiceToDCSIntegrationTest, SequenceExecution) {
    std::string transcript = "rig for landing";
    
    app_->ProcessTranscript(transcript);
    
    // Wait for sequence to complete (timeout 5 seconds)
    for (int i = 0; i < 50 && app_->IsSequenceRunning(); ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    
    // Verify all steps executed
    EXPECT_TRUE(mockDCS_.WasControlSent("GEAR_LEVER"));
    EXPECT_TRUE(mockDCS_.WasControlSent("FLAP_SWITCH"));
    EXPECT_TRUE(mockDCS_.WasControlSent("HOOK_LEVER"));
}
```

---

## 🎭 Functional Testing

### Manual Test Procedures

**File: `tests/functional/voice_recognition_test.md`**

```markdown
# Voice Recognition Test

## Test Case 1: Basic Commands

**Setup:**
1. Start DCS World with F-4E
2. Launch Jester application
3. Ensure microphone working

**Test Steps:**
1. Say: "Gear down"
2. Verify: Landing gear extends
3. Say: "Gear up"
4. Verify: Landing gear retracts

**Expected:**
- Clear acknowledgment from Jester
- Gear moves correctly
- No delay >1 second

## Test Case 2: Natural Variations

**Test Steps:**
1. Say: "Lower the gear"
2. Say: "Put the gear down"
3. Say: "Landing gear down"

**Expected:**
- All variations recognized as GEAR_DOWN
- Same result as basic command
```

---

## ⚡ Performance Testing

### Latency Benchmarks

**File: `tests/performance/test_latency.cpp`**

```cpp
#include <gtest/gtest.h>
#include <chrono>
#include "lean_jve/lean_voice_engine.h"

using namespace std::chrono;

class PerformanceTest : public ::testing::Test {
protected:
    LeanJVE::LeanVoiceEngine engine_;
    
    void SetUp() override {
        engine_.Initialize("models");
    }
};

TEST_F(PerformanceTest, TTSLatency) {
    auto start = high_resolution_clock::now();
    
    std::vector<float> audio;
    int sampleRate;
    engine_.GetTTS()->Synthesize("roger gear down", audio, sampleRate);
    
    auto end = high_resolution_clock::now();
    auto duration = duration_cast<milliseconds>(end - start).count();
    
    // TTS should complete in <300ms
    EXPECT_LT(duration, 300);
    
    std::cout << "TTS latency: " << duration << "ms" << std::endl;
}

TEST_F(PerformanceTest, ASRLatency) {
    // Load test audio (3 seconds of speech)
    std::vector<float> testAudio = LoadTestAudio("test_speech.wav");
    
    auto start = high_resolution_clock::now();
    
    std::string transcription = engine_.GetASR()->Transcribe(testAudio);
    
    auto end = high_resolution_clock::now();
    auto duration = duration_cast<milliseconds>(end - start).count();
    
    // ASR should complete in <500ms for 3 seconds of audio
    EXPECT_LT(duration, 500);
    
    std::cout << "ASR latency: " << duration << "ms" << std::endl;
}

TEST_F(PerformanceTest, EndToEndLatency) {
    auto start = high_resolution_clock::now();
    
    // Simulate: audio capture → ASR → intent → response → TTS
    std::string transcript = "gear down";
    auto intent = ResolveIntent(transcript);
    auto response = GenerateResponse(intent);
    std::vector<float> audio;
    int sr;
    engine_.GetTTS()->Synthesize(response, audio, sr);
    
    auto end = high_resolution_clock::now();
    auto duration = duration_cast<milliseconds>(end - start).count();
    
    // Total latency should be <1 second
    EXPECT_LT(duration, 1000);
    
    std::cout << "End-to-end latency: " << duration << "ms" << std::endl;
}
```

---

## 📊 Test Coverage

### Coverage Goals

- **Unit tests**: >80% code coverage
- **Integration tests**: All critical paths
- **Functional tests**: All user scenarios
- **Performance tests**: All latency-critical operations

### Running Coverage

```bash
# Install gcov/lcov
sudo apt-get install lcov

# Build with coverage flags
cmake -B build -DCMAKE_BUILD_TYPE=Debug -DENABLE_COVERAGE=ON
cmake --build build

# Run tests
cd build
ctest

# Generate coverage report
lcov --capture --directory . --output-file coverage.info
lcov --remove coverage.info '/usr/*' --output-file coverage.info
genhtml coverage.info --output-directory coverage_report

# View report
firefox coverage_report/index.html
```

---

## 🤖 Continuous Testing

### GitHub Actions Workflow

**File: `.github/workflows/tests.yml`**

```yaml
name: Tests

on: [push, pull_request]

jobs:
  test:
    runs-on: windows-latest
    
    steps:
    - uses: actions/checkout@v2
    
    - name: Install dependencies
      run: |
        choco install cmake
    
    - name: Configure
      run: cmake -B build -G "Visual Studio 17 2022" -A x64
    
    - name: Build
      run: cmake --build build --config Release
    
    - name: Run tests
      run: |
        cd build
        ctest -C Release --output-on-failure
    
    - name: Upload test results
      if: always()
      uses: actions/upload-artifact@v2
      with:
        name: test-results
        path: build/Testing/Temporary/LastTest.log
```

---

## ✅ Test Checklist

### Unit Tests
- [ ] Phonemizer
- [ ] Pattern matcher
- [ ] Intent resolver
- [ ] Sequence engine
- [ ] Aircraft modules
- [ ] Mode handlers
- [ ] DCS integration

### Integration Tests
- [ ] Voice input → DCS output
- [ ] Sequence execution
- [ ] Checklist flow
- [ ] Mode switching
- [ ] Aircraft switching

### Functional Tests
- [ ] All 8 modes operational
- [ ] All F-4E commands work
- [ ] All F-14 commands work
- [ ] Natural language variations
- [ ] Error handling

### Performance Tests
- [ ] TTS latency <300ms
- [ ] ASR latency <500ms
- [ ] End-to-end <1000ms
- [ ] Memory usage reasonable
- [ ] CPU usage acceptable

---

**Next:** [09_Checklist_And_Validation.md](./09_Checklist_And_Validation.md)
