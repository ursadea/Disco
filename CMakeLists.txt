# CMakeList.txt : CMake project for JesterVoiceControlSystem, include source and define
# project specific logic here.
#
cmake_minimum_required(VERSION 3.10)

# Enable Hot Reload for MSVC compilers if supported.
if (POLICY CMP0141)
  cmake_policy(SET CMP0141 NEW)
  set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT "$<IF:$<AND:$<C_COMPILER_ID:MSVC>,$<CXX_COMPILER_ID:MSVC>>,$<$<CONFIG:Debug,RelWithDebInfo>:EditAndContinue>,$<$<CONFIG:Debug,RelWithDebInfo>:ProgramDatabase>>")
endif()

project("JesterVoiceControlSystem" VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Output directories
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)

# Find or fetch nlohmann/json
find_package(nlohmann_json 3.11.0 QUIET)
if(NOT nlohmann_json_FOUND)
    message(STATUS "nlohmann_json not found, fetching from GitHub...")
    include(FetchContent)
    FetchContent_Declare(
        nlohmann_json
        URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
    )
    FetchContent_MakeAvailable(nlohmann_json)
endif()

# Source files
set(CORE_SOURCES
    src/core/application.cpp
    src/core/config_manager.cpp
    src/core/log_manager.cpp
    src/core/event_bus.cpp
)

set(CORE_HEADERS
    src/core/application.h
    src/core/config_manager.h
    src/core/log_manager.h
    src/core/event_bus.h
    src/core/types.h
)

set(CONVERSATION_SOURCES
    src/conversation/intent.cpp
    src/conversation/pattern_matcher.cpp
    src/conversation/conversation_context.cpp
    src/conversation/intent_resolver.cpp
    src/conversation/conversation_manager.cpp
    src/conversation/pattern_loader.cpp
    src/conversation/conversation_subsystem.cpp
)

set(CONVERSATION_HEADERS
    src/conversation/intent.h
    src/conversation/pattern_matcher.h
    src/conversation/conversation_context.h
    src/conversation/intent_resolver.h
    src/conversation/conversation_manager.h
    src/conversation/pattern_loader.h
    src/conversation/conversation_subsystem.h
)

set(DCS_SOURCES
    src/dcs/dcs_connection.cpp
    src/dcs/dcs_state.cpp
    src/dcs/dcs_manager.cpp
    src/dcs/mock_dcs_connection.cpp
    src/dcs/control_definitions.cpp
)

set(DCS_HEADERS
    src/dcs/dcs_connection.h
    src/dcs/dcs_state.h
    src/dcs/dcs_manager.h
    src/dcs/mock_dcs_connection.h
    src/dcs/control_definitions.h
)

set(UI_SOURCES
    src/ui/nuklear_ui.cpp
    src/ui/ui_manager.cpp
)

set(UI_HEADERS
    src/ui/nuklear_ui.h
    src/ui/ui_manager.h
    src/ui/nuklear.h
    src/ui/nuklear_gdi.h
)

# Add source to this project's executable.
add_executable(JesterVoiceControlSystem 
    "JesterVoiceControlSystem.cpp" 
    "JesterVoiceControlSystem.h"
    ${CORE_SOURCES}
    ${CORE_HEADERS}
    ${CONVERSATION_SOURCES}
    ${CONVERSATION_HEADERS}
    ${DCS_SOURCES}
    ${DCS_HEADERS}
    ${UI_SOURCES}
    ${UI_HEADERS}
)

target_include_directories(JesterVoiceControlSystem PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(JesterVoiceControlSystem PRIVATE nlohmann_json::nlohmann_json)

# Link Windows libraries if using UI
if(MSVC)
    target_link_libraries(JesterVoiceControlSystem PRIVATE gdi32 user32 msimg32)
endif()

# Compiler warnings
if(MSVC)
    target_compile_options(JesterVoiceControlSystem PRIVATE /W4)
else()
    target_compile_options(JesterVoiceControlSystem PRIVATE -Wall -Wextra -Wpedantic)
endif()

# Install
install(TARGETS JesterVoiceControlSystem DESTINATION bin)
install(DIRECTORY data/ DESTINATION data)

# Optional: Build conversation demo
option(BUILD_DEMOS "Build demonstration programs" ON)
if(BUILD_DEMOS)
    add_executable(conversation_demo
        tests/conversation_demo.cpp
        ${CONVERSATION_SOURCES}
        ${CONVERSATION_HEADERS}
    )

    target_include_directories(conversation_demo PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(conversation_demo PRIVATE nlohmann_json::nlohmann_json)

    if(MSVC)
        target_compile_options(conversation_demo PRIVATE /W4)
    else()
        target_compile_options(conversation_demo PRIVATE -Wall -Wextra -Wpedantic)
    endif()

    install(TARGETS conversation_demo DESTINATION bin)

    # DCS integration demo
    add_executable(dcs_demo
        tests/dcs_demo.cpp
        ${DCS_SOURCES}
        ${DCS_HEADERS}
        ${CORE_SOURCES}
        ${CORE_HEADERS}
    )

    target_include_directories(dcs_demo PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(dcs_demo PRIVATE nlohmann_json::nlohmann_json)

    if(MSVC)
        target_compile_options(dcs_demo PRIVATE /W4)
    else()
        target_compile_options(dcs_demo PRIVATE -Wall -Wextra -Wpedantic)
    endif()

    install(TARGETS dcs_demo DESTINATION bin)

    # UI demo
    add_executable(ui_demo
        tests/ui_demo.cpp
        ${UI_SOURCES}
        ${UI_HEADERS}
    )

    target_include_directories(ui_demo PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

    if(MSVC)
        target_compile_options(ui_demo PRIVATE /W4)
        target_link_libraries(ui_demo PRIVATE gdi32 user32 msimg32)
    else()
        target_compile_options(ui_demo PRIVATE -Wall -Wextra -Wpedantic)
    endif()

    install(TARGETS ui_demo DESTINATION bin)
endif()
