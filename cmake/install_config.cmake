# ========================================
# Jester Voice Control System
# Installation Configuration
# ========================================

# Install main executable
install(TARGETS JesterVoiceControlSystem
    RUNTIME DESTINATION bin
    COMPONENT Runtime
)

# Install data files (config, patterns, aircraft definitions)
install(DIRECTORY ${CMAKE_SOURCE_DIR}/data/config/
    DESTINATION share/jester/config
    COMPONENT Data
    PATTERN ".gitignore" EXCLUDE
)

install(DIRECTORY ${CMAKE_SOURCE_DIR}/data/patterns/
    DESTINATION share/jester/patterns
    COMPONENT Data
    FILES_MATCHING PATTERN "*.json"
)

install(DIRECTORY ${CMAKE_SOURCE_DIR}/data/aircraft/
    DESTINATION share/jester/aircraft
    COMPONENT Data
    FILES_MATCHING PATTERN "*.json"
)

# Install runtime DLLs (Windows only)
if(WIN32)
    # miniaudio is header-only, no DLL needed

    # Future: ONNX Runtime DLL
    # if(ONNXRUNTIME_FOUND)
    #     install(FILES ${ONNXRUNTIME_DLL}
    #         DESTINATION bin
    #         COMPONENT Runtime
    #     )
    # endif()
endif()

# Install documentation
install(FILES
    ${CMAKE_SOURCE_DIR}/README.md
    ${CMAKE_SOURCE_DIR}/QUICKSTART.md
    ${CMAKE_SOURCE_DIR}/LICENSE
    DESTINATION share/jester/doc
    COMPONENT Documentation
    OPTIONAL
)

# Create installation package
set(CPACK_PACKAGE_NAME "Jester")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_PACKAGE_VENDOR "Jester Development Team")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Voice Control System for DCS World")

# Only set license if file exists
if(EXISTS "${CMAKE_SOURCE_DIR}/LICENSE")
    set(CPACK_RESOURCE_FILE_LICENSE "${CMAKE_SOURCE_DIR}/LICENSE")
endif()

# Only set readme if file exists
if(EXISTS "${CMAKE_SOURCE_DIR}/README.md")
    set(CPACK_RESOURCE_FILE_README "${CMAKE_SOURCE_DIR}/README.md")
endif()

# Package components
set(CPACK_COMPONENTS_ALL Runtime Data Documentation)
set(CPACK_COMPONENT_RUNTIME_REQUIRED TRUE)

# Platform-specific package formats
if(WIN32)
    set(CPACK_GENERATOR "ZIP;NSIS")
    set(CPACK_NSIS_DISPLAY_NAME "Jester Voice Control")
    set(CPACK_NSIS_PACKAGE_NAME "Jester")
    set(CPACK_NSIS_MODIFY_PATH ON)
elseif(UNIX AND NOT APPLE)
    set(CPACK_GENERATOR "TGZ;DEB")
    set(CPACK_DEBIAN_PACKAGE_MAINTAINER "Jester Development Team")
    set(CPACK_DEBIAN_PACKAGE_SECTION "games")
elseif(APPLE)
    set(CPACK_GENERATOR "TGZ;DragNDrop")
endif()

include(CPack)

message(STATUS "Installation configured:")
message(STATUS "  Install prefix: ${CMAKE_INSTALL_PREFIX}")
message(STATUS "  Package format: ${CPACK_GENERATOR}")
