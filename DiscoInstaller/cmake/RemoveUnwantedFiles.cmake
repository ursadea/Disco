# RemoveUnwantedFiles.cmake
# Called as a cmake -P script during staging.
# Removes VCS / development files that must not ship in the installer payload.
# Variables expected from the caller:
#   STAGING_DIR  — root of the staging tree

cmake_minimum_required(VERSION 3.20)

if(NOT DEFINED STAGING_DIR OR NOT EXISTS "${STAGING_DIR}")
    message(FATAL_ERROR "RemoveUnwantedFiles: STAGING_DIR not set or does not exist")
endif()

# Patterns to purge from the staging tree
set(_UNWANTED_PATTERNS
    ".gitignore"
    ".gitkeep"
    ".gitattributes"
    "README.md"
    "*.md"
)

foreach(_pattern IN LISTS _UNWANTED_PATTERNS)
    file(GLOB_RECURSE _matches
        LIST_DIRECTORIES false
        "${STAGING_DIR}/${_pattern}"
    )
    foreach(_f IN LISTS _matches)
        file(REMOVE "${_f}")
        message(STATUS "Staging: removed unwanted file: ${_f}")
    endforeach()
endforeach()
