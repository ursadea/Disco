# ============================================================================
# Disco Flight Assistant - Makefile
# ============================================================================
# This Makefile works with NMAKE (Visual Studio's make tool)
# Usage: nmake [target]
#
# Targets:
#   all          - Configure and build (default)
#   configure    - Run CMake configuration
#   build        - Build the project
#   voice        - Build and run voice test
#   clean        - Remove build directory
#   rebuild      - Clean + configure + build
# ============================================================================

# Configuration
BUILD_DIR=build
CONFIG=Release
GENERATOR="Visual Studio 18 2026"
VOICE_TEST=$(BUILD_DIR)\voice_engine\$(CONFIG)\test_e2e_voice.exe

# Default target
all: configure build

# ============================================================================
# Configure CMake
# ============================================================================
configure:
	@echo.
	@echo ========================================
	@echo   Configuring CMake
	@echo ========================================
	@if not exist $(BUILD_DIR) mkdir $(BUILD_DIR)
	cmake -B $(BUILD_DIR) -G $(GENERATOR) -A x64 -S .

# ============================================================================
# Build project
# ============================================================================
build:
	@echo.
	@echo ========================================
	@echo   Building project
	@echo ========================================
	cmake --build $(BUILD_DIR) --config $(CONFIG)

# ============================================================================
# Build specific targets
# ============================================================================
voice: configure
	@echo.
	@echo ========================================
	@echo   Building voice test
	@echo ========================================
	cmake --build $(BUILD_DIR) --config $(CONFIG) --target test_e2e_voice
	@echo.
	@echo Voice test built: $(VOICE_TEST)
	@echo To run: cd $(BUILD_DIR)\voice_engine\$(CONFIG) ^&^& test_e2e_voice.exe

# ============================================================================
# Clean build
# ============================================================================
clean:
	@echo.
	@echo ========================================
	@echo   Cleaning build directory
	@echo ========================================
	@if exist $(BUILD_DIR) rmdir /S /Q $(BUILD_DIR)

# ============================================================================
# Rebuild everything
# ============================================================================
rebuild: clean all

# ============================================================================
# Download voice dependencies
# ============================================================================
deps:
	@echo.
	@echo ========================================
	@echo   Downloading voice dependencies
	@echo ========================================
	@cd voice_engine && powershell -ExecutionPolicy Bypass -File scripts\00_download_sherpa.ps1
	@powershell -ExecutionPolicy Bypass -File voice_engine\scripts\01_download_models.ps1

# ============================================================================
# Help
# ============================================================================
help:
	@echo.
	@echo Disco Flight Assistant - Build System
	@echo ======================================
	@echo.
	@echo Targets:
	@echo   all          Configure and build (default)
	@echo   configure    Run CMake configuration
	@echo   build        Build the project
	@echo   voice        Build voice test
	@echo   clean        Remove build directory
	@echo   rebuild      Clean + configure + build
	@echo   deps         Download voice dependencies
	@echo   help         Show this help
	@echo.
	@echo Examples:
	@echo   nmake               Build everything
	@echo   nmake voice         Build voice test only
	@echo   nmake rebuild       Clean rebuild
	@echo   nmake deps          Download voice models
	@echo.
