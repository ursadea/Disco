Disco Flight Assistant — Technology Report
Languages
•	C++ (C++20 standard)
Build Tools
•	CMake (Minimum required: 3.20, In use: 4.2.3-msvc3)
•	Ninja (as primary generator for command-line builds)
•	Visual Studio (for IDE integration, version 18 2025+)
Compilers
•	Microsoft Visual C++ (MSVC, version compatible with Visual Studio 2026)
•	x64 architecture required (32-bit/x86 not supported)
Test Frameworks
•	Google Test (GTest, v1.14.0)
TTS (Text-to-Speech) and ASR (Automatic Speech Recognition) Dependencies
•	Sherpa-ONNX (for TTS and ASR, integrated via voice_engine)
•	Piper models (for TTS, used by Sherpa-ONNX)
•	Zipformer (for ASR, used by Sherpa-ONNX)
•	espeak-ng (DLL present for TTS support)
Other Third-Party Libraries
•	nlohmann/json (for JSON parsing)
•	miniaudio (for audio subsystem, header-only)
•	wxWidgets (for UI, optional, requires setup script)
•	Windows system libraries: user32, ws2_32, winmm, ole32, comctl32, rpcrt4, oleaut32, uuid
Other Tools/Technologies
•	CTest (for test discovery and execution)
•	FetchContent (CMake module for dependency management)
•	Custom scripts for wxWidgets setup and model downloads