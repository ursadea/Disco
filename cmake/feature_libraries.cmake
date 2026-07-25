# ========================================
# Disco Flight Assistant - Feature Libraries
# ========================================
# This module defines the split disco_core into feature-specific libraries
# for better dependency management and build flexibility.
#
# Architecture:
#   disco_core_base    - Core application infrastructure (no external deps)
#   disco_core_dcs     - DCS integration (depends on base + ws2_32)
#   disco_core_voice   - Audio/Voice features (depends on base + voice_engine)
#   disco_core_ui      - UI layer (depends on base + wxWidgets)
#
# This allows consumers to link only the features they need, reducing
# unnecessary dependencies and improving build times.

# ========================================
# disco_core_base - Core Infrastructure
# ========================================
# Foundational types, event system, logging, config, utilities
set(DISCO_CORE_BASE_SOURCES
    src/core/config_manager.cpp
    src/core/log_manager.cpp
    src/core/event_bus.cpp
    src/ui/ui_event_queue.cpp
    
    src/util/thread_safe_queue.h
)

set(DISCO_CORE_BASE_HEADERS
    src/core/config_manager.h
    src/core/log_manager.h
    src/core/event_bus.h
    src/core/types.h
    src/ui/ui_event_queue.h
)

add_library(disco_core_base STATIC
    ${DISCO_CORE_BASE_SOURCES}
    ${DISCO_CORE_BASE_HEADERS}
)

target_include_directories(disco_core_base PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)
target_link_libraries(disco_core_base PUBLIC nlohmann_json::nlohmann_json)

# voice pipeline — application.cpp needs this flag to compile the
# ConversationSubsystem / VoiceManager initialization blocks.
if(DISCO_BUILD_AUDIO AND MINIAUDIO_FOUND)
    target_compile_definitions(disco_core_base PUBLIC DISCO_HAS_AUDIO=1)
endif()
target_compile_definitions(disco_core_base PUBLIC DISCO_HAS_DCS=1)

# ========================================
# disco_core_dcs - DCS Integration
# ========================================
# DCS connection, state, command tables, export interface
set(DISCO_CORE_DCS_SOURCES
    src/dcs/dcs_connection.cpp
    src/dcs/dcs_state.cpp
    src/dcs/dcs_manager.cpp
    src/dcs/mock_dcs_connection.cpp
    src/dcs/control_definitions.cpp
    src/dcs/DiscoExportInterface.cpp
)

set(DISCO_CORE_DCS_HEADERS
    src/dcs/dcs_connection.h
    src/dcs/dcs_state.h
    src/dcs/dcs_manager.h
    src/dcs/mock_dcs_connection.h
    src/dcs/control_definitions.h
    src/dcs/DiscoExportInterface.h
)

add_library(disco_core_dcs STATIC
    ${DISCO_CORE_DCS_SOURCES}
    ${DISCO_CORE_DCS_HEADERS}
)

target_include_directories(disco_core_dcs PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(disco_core_dcs 
    PUBLIC 
        disco_core_base
        disco_io       # disco-io command dispatch + control registry
)
if(WIN32)
    target_link_libraries(disco_core_dcs PUBLIC ws2_32)  # Winsock for UDP
endif()
target_compile_definitions(disco_core_dcs PUBLIC DISCO_HAS_DCS=1)

# ========================================
# disco_core_voice - Audio/Voice Features
# ========================================
# Audio device management, voice manager (wraps disco_voice_engine)
set(DISCO_CORE_VOICE_SOURCES
    src/audio/miniaudio_impl.cpp
    src/audio/audio_device_manager.cpp
    src/audio/audio_input.cpp
    src/audio/audio_output.cpp
    src/audio/audio_manager.cpp
    src/audio/voice_manager.cpp
)

set(DISCO_CORE_VOICE_HEADERS
    src/audio/audio_device_manager.h
    src/audio/audio_input.h
    src/audio/audio_output.h
    src/audio/audio_manager.h
    src/audio/voice_manager.h
)

if(DISCO_BUILD_AUDIO AND MINIAUDIO_FOUND)
    add_library(disco_core_voice STATIC
        ${DISCO_CORE_VOICE_SOURCES}
        ${DISCO_CORE_VOICE_HEADERS}
    )
    
    target_include_directories(disco_core_voice 
        PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src
        PRIVATE 
            ${CMAKE_SOURCE_DIR}/voice_engine/external/miniaudio
            ${CMAKE_CURRENT_SOURCE_DIR}/voice_engine/include
    )
    
    target_link_libraries(disco_core_voice 
        PUBLIC 
            disco_core_base
            disco_voice_engine
    )
    
    target_compile_definitions(disco_core_voice PUBLIC DISCO_HAS_AUDIO=1)
    
    message(STATUS "  ✓ disco_core_voice library created")
else()
    # Create empty interface library when audio is disabled
    add_library(disco_core_voice INTERFACE)
    message(STATUS "  ⊘ disco_core_voice disabled (audio subsystem not enabled)")
endif()

# ========================================
# disco_core_ui - UI Layer
# ========================================
# wxWidgets-based UI panels and application
set(DISCO_CORE_UI_SOURCES
    src/ui/disco_ui_state.cpp
)

set(DISCO_CORE_UI_HEADERS
    src/ui/disco_ui_state.h
    src/ui/UIEvents.h
    src/ui/disco_theme.h
    src/ui/DiscoApp.h
    src/ui/MainFrame.h
    src/ui/DiscoConnectionPanel.h
    src/ui/DiscoModePanel.h
    src/ui/DiscoSoundPanel.h
    src/ui/DiscoDebugPanel.h
    src/ui/MonitorPanel.h
    src/ui/ChecklistPanel.h
    src/ui/ConfigPanel.h
    src/ui/DebugPanel.h
)

set(DISCO_CORE_UI_WX_SOURCES
    src/ui/DiscoApp.cpp
    src/ui/MainFrame.cpp
    src/ui/DiscoConnectionPanel.cpp
    src/ui/DiscoModePanel.cpp
    src/ui/DiscoSoundPanel.cpp
    src/ui/DiscoDebugPanel.cpp
    src/ui/MonitorPanel.cpp
    src/ui/ChecklistPanel.cpp
    src/ui/ConfigPanel.cpp
    src/ui/DebugPanel.cpp
)

if(DISCO_BUILD_UI AND DISCO_WX_FOUND)
    add_library(disco_core_ui STATIC
        ${DISCO_CORE_UI_SOURCES}
        ${DISCO_CORE_UI_HEADERS}
        ${DISCO_CORE_UI_WX_SOURCES}
    )
    
    target_include_directories(disco_core_ui 
        PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src
        PRIVATE ${wxWidgets_INCLUDE_DIRS}
    )
    
    target_link_libraries(disco_core_ui 
        PUBLIC disco_core
        PRIVATE ${wxWidgets_LIBRARIES}
    )
    if(WIN32)
        target_link_libraries(disco_core_ui PRIVATE comctl32 rpcrt4 oleaut32 uuid)
    endif()
    
    target_compile_definitions(disco_core_ui 
        PRIVATE
            ${wxWidgets_DEFINITIONS}
            $<$<CONFIG:Debug>:${wxWidgets_DEFINITIONS_DEBUG}>
    )
    
    message(STATUS "  ✓ disco_core_ui library created (wxWidgets)")
else()
    # UI state management still available without wxWidgets
    add_library(disco_core_ui STATIC
        ${DISCO_CORE_UI_SOURCES}
        ${DISCO_CORE_UI_HEADERS}
    )
    
    target_include_directories(disco_core_ui PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(disco_core_ui PUBLIC disco_core_base)
    target_compile_definitions(disco_core_ui PUBLIC DISCO_NO_WX=1)
    
    message(STATUS "  ⊘ disco_core_ui created without wxWidgets (console mode)")
endif()

# ========================================
# disco_core - Unified Library (Backward Compatibility)
# ========================================
# Maintains the existing disco_core target as an interface that links all
# feature libraries together. This preserves compatibility with existing
# targets while allowing new targets to link only specific features.

# Conversation, AI Monitor, Modes, Aircraft, Sequencing, and the main
# Application orchestrator remain in disco_core.
set(DISCO_CORE_REMAINING_SOURCES
    src/core/application.cpp

    src/conversation/intent.cpp
    src/conversation/pattern_matcher.cpp
    src/conversation/conversation_context.cpp
    src/conversation/intent_resolver.cpp
    src/conversation/conversation_manager.cpp
    src/conversation/pattern_loader.cpp
    src/conversation/conversation_subsystem.cpp
    src/conversation/PhraseResolver.cpp
    src/conversation/IntentPipeline.cpp
    
    src/banter/banter_engine.cpp
    
    src/ai_monitor/ai_crew_monitor.cpp
    
    src/modes/mode_handler.cpp
    src/modes/direct_control_mode.cpp
    src/modes/information_mode.cpp
    src/modes/wso_control_mode.cpp
    src/modes/wso_task_automation_mode.cpp
    src/modes/educational_mode.cpp
    
    src/aircraft/aircraft_factory.cpp
    src/aircraft/f4e_module.cpp
    src/aircraft/f14_module.cpp
    
    src/sequencing/SequenceDefinition.cpp
    src/sequencing/ChecklistDefinition.cpp
    src/sequencing/ChecklistLibrary.cpp
    src/sequencing/SequenceRunner.cpp
    src/sequencing/ChecklistManager.cpp
)

set(DISCO_CORE_REMAINING_HEADERS
    src/core/application.h

    src/conversation/intent.h
    src/conversation/pattern_matcher.h
    src/conversation/conversation_context.h
    src/conversation/intent_resolver.h
    src/conversation/conversation_manager.h
    src/conversation/pattern_loader.h
    src/conversation/conversation_subsystem.h
    src/conversation/IntentResult.h
    src/conversation/PhraseResolver.h
    src/conversation/IntentPipeline.h
    
    src/banter/banter_engine.h
    
    src/ai_monitor/ai_activity_state.h
    src/ai_monitor/ai_crew_monitor.h
    
    src/modes/mode_handler.h
    src/modes/direct_control_mode.h
    src/modes/information_mode.h
    src/modes/wso_control_mode.h
    src/modes/wso_task_automation_mode.h
    src/modes/educational_mode.h
    
    src/aircraft/aircraft_module.h
    src/aircraft/f4e_module.h
    src/aircraft/f14_module.h
    
    src/sequencing/SequenceDefinition.h
    src/sequencing/ChecklistDefinition.h
    src/sequencing/ChecklistLibrary.h
    src/sequencing/SequenceRunner.h
    src/sequencing/ChecklistManager.h
)

add_library(disco_core STATIC
    ${DISCO_CORE_REMAINING_SOURCES}
    ${DISCO_CORE_REMAINING_HEADERS}
)

target_include_directories(disco_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/disco-io/include
)

# Link all feature libraries (UI is separate because it depends back on Application)
target_link_libraries(disco_core 
    PUBLIC 
        disco_core_base
        disco_core_dcs
)

# Voice library only linked when audio is enabled
if(DISCO_BUILD_AUDIO AND MINIAUDIO_FOUND)
    target_link_libraries(disco_core PUBLIC disco_core_voice)
endif()

message(STATUS "")
message(STATUS "Feature Libraries Configuration:")
message(STATUS "  ✓ disco_core_base  - Core infrastructure")
if(WIN32)
    message(STATUS "  ✓ disco_core_dcs   - DCS integration (ws2_32)")
else()
    message(STATUS "  ✓ disco_core_dcs   - DCS integration (POSIX sockets)")
endif()
if(DISCO_BUILD_AUDIO AND MINIAUDIO_FOUND)
    message(STATUS "  ✓ disco_core_voice - Audio/Voice (disco_voice_engine)")
else()
    message(STATUS "  ⊘ disco_core_voice - Disabled")
endif()
if(DISCO_BUILD_UI AND DISCO_WX_FOUND)
    message(STATUS "  ✓ disco_core_ui    - UI layer (wxWidgets)")
else()
    message(STATUS "  ⊘ disco_core_ui    - Console mode only")
endif()
message(STATUS "  ✓ disco_core       - Unified library (all features)")
message(STATUS "")
