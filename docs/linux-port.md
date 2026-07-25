1. Audio Backend Recommendation

Bazzite uses PipeWire as its audio server. PipeWire provides a PulseAudio-compatible service, so the simplest and most portable choice is to build miniaudio with PulseAudio support.

Backend	Pros	Cons	Recommendation
PulseAudio	Works everywhere; PipeWire has native PulseAudio compatibility; Flatpak supports it via --socket=pulseaudio	One extra libpulse dependency	Use this.
ALSA	Direct, no PulseAudio layer	On PipeWire systems it goes through alsa-pipewire plugin; flaky in Flatpak	Avoid for Flatpak.
JACK	Lowest latency, good for pro audio	Requires JACK server setup; extra Flatpak permissions	Only if you need sub-10ms latency.
PipeWire native	No extra layer	miniaudio does not have a native PipeWire backend; would need custom code	Not worth it.
Verdict: compile with libpulse-dev (Fedora: libpulseaudio-devel) and let miniaudio’s PulseAudio backend talk to PipeWire. In Flatpak, add --socket=pulseaudio to the manifest.

2. Proton-GE + Flatpak Networking Reality

The big assumption is that DCS under Proton-GE and the Disco Flatpak can see the same UDP endpoints.

Proton/GE-Proton typically runs in the host network namespace (not isolated). DCS’s Lua plugin will bind 127.0.0.1:7780 and send to 127.0.0.1:7779.
Flatpak with --share=network also joins the host network namespace, so 127.0.0.1 inside the Flatpak is the same 127.0.0.1 as the host.
Therefore, Disco’s default config should work as-is: 127.0.0.1:7779 (listen for telemetry), 127.0.0.1:7780 (send commands).

What we must verify early:

Can a small test UDP listener inside a Flatpak receive packets from DCS under Proton-GE?
If not, we may need to bind to the host’s LAN IP instead of loopback, or adjust Proton’s launch options.
Plan: include a simple UDP loopback diagnostic tool in Phase 2.

3. Revised Phases (GUI-first, Flatpak-final)

Phase 0 — Dev Environment Setup

Use a Fedora toolbox on Bazzite:

toolbox create disco-dev
toolbox enter disco-dev
sudo dnf install -y \
  cmake ninja-build gcc-c++ \
  wxGTK-devel libpulseaudio-devel \
  alsa-lib-devel \
  espeak-ng espeak-ng-devel \
  nlohmann-json-devel gtest-devel \
  p7zip p7zip-plugins
Notes:

wxGTK-devel gives you the GTK3 build of wxWidgets (needed for Linux GUI).
libpulseaudio-devel enables the PulseAudio backend in miniaudio.
espeak-ng is needed for phoneme generation in the TTS pipeline.
Sherpa-ONNX and ONNX Runtime are not in Fedora repos; we will download/build them separately.
Phase 1 — Linux GUI + Core Compile

Goal: cmake --preset linux-release configures, and DiscoFlightAssistant builds with the GUI.

Changes:

Add Linux CMake presets in CMakePresets.json.
Guard Windows-only libs in CMakeLists.txt and cmake/feature_libraries.cmake.
Update cmake/wxwidgets.cmake to use system wxGTK on Linux (find_package(wxWidgets COMPONENTS core base adv)).
Replace __argc/__argv in src/ui/DiscoApp.cpp with wxApp::argc / wxApp::argv.
Replace wxBITMAP_TYPE_ICO_RESOURCE in src/ui/MainFrame.cpp with a file-based icon (e.g., data/images/icon.png or app.ico).
Keep voice disabled (DISCO_BUILD_AUDIO=OFF) and skip disco-io temporarily so the GUI builds first.
Deliverable: A GUI binary that launches on Linux (no voice, no DCS yet).

Phase 2 — disco-io + DCS UDP on Linux

Goal: Disco can send/receive UDP to DCS under Proton-GE.

Changes:

Remove the if(NOT WIN32) FATAL_ERROR in disco-io/CMakeLists.txt.
Replace ws2_32 link with POSIX sockets.
Port disco-io/src/command_sender.cpp and udp_receiver.cpp to POSIX (#ifdef _WIN32 branches).
Port disco-io/tests/test_command_sender.cpp and test_disco_io.cpp.
Update disco-io/CMakeLists.txt to link pthread (and rt if needed).
Add a small UDP diagnostic tool (e.g., tools/udp_loopback_test.cpp) that binds 7779 and sends a PING to 7780, to verify Proton/Flatpak loopback.
Deliverable: disco_io_unit_tests pass; DiscoFlightAssistant can connect to DCS under Proton.

Phase 3 — Voice Pipeline on Linux

Goal: Voice input/output works.

Changes:

Obtain Linux Sherpa-ONNX binaries:
Option A: download prebuilt sherpa-onnx-linux-x64 from k2-fsa releases.
Option B: build from source in toolbox.
Update voice_engine/CMakeLists.txt to use .so files and Linux library names.
Replace bundled Windows espeak-ng with system libespeak-ng and espeak-ng-data.
Add Linux equivalents of the PowerShell model download scripts (shell scripts).
Link pthread, dl, m, and libpulse.
Implement real audio device selection in AudioInput/AudioOutput/VoiceManager (currently ignored on all platforms).
Reimplement DiscoSoundPanel::PopulateDevices() using AudioDeviceManager instead of Windows MMDevice.
Deliverable: Voice commands work end-to-end on Linux.

Phase 4 — Linux Native Packaging

Goal: A non-Flatpak Linux build works for local testing.

Changes:

Disable DiscoInstaller/ on Linux (it is Windows-only).
Update CPack to use TGZ;RPM or DEB generators.
Ensure data/ is copied next to the binary.
Add a launcher script that sets LD_LIBRARY_PATH if Sherpa/ONNX libs are bundled.
Deliverable: cmake --install produces a usable tarball.

Phase 5 — Flatpak

Goal: Distribute on Bazzite via Flatpak.

Approach:

Create flatpak/org.disco.DiscoFlightAssistant.yml manifest.
Use the org.freedesktop.Platform runtime (or org.freedesktop.Sdk for building).
Build wxWidgets as a module if not in the runtime, or use runtime-provided wxGTK if available.
Build Sherpa-ONNX and ONNX Runtime as modules (or download prebuilt Linux binaries).
Build espeak-ng as a module if not in the runtime.
Add permissions:
--share=network (for DCS UDP)
--socket=pulseaudio (for voice I/O)
--device=all (if USB headset selection matters)
--filesystem=xdg-documents or host if users want to load custom configs/data
Make the app read config from a Flatpak-writable path (e.g., ~/.var/app/org.disco.DiscoFlightAssistant/config/) instead of requiring C:/Disco/config.
Deliverable: Installable .flatpak file.

4. Specific File Changes (Condensed)

Build System

CMakePresets.json — add linux-release and linux-debug.
CMakeLists.txt — guard WIN32_EXECUTABLE, MSVC CRT libs, Windows system libs.
cmake/feature_libraries.cmake — guard comctl32 rpcrt4 oleaut32 uuid.
cmake/wxwidgets.cmake — use system wxGTK on Linux.
disco-io/CMakeLists.txt — remove FATAL_ERROR, make ws2_32 conditional.
voice_engine/CMakeLists.txt — detect Linux Sherpa-ONNX .so.
Source

src/ui/DiscoApp.cpp — wxApp::argc / argv.
src/ui/MainFrame.cpp — file-based icon.
src/ui/DiscoSoundPanel.cpp — use AudioDeviceManager for device list.
src/ui/ConfigPanel.cpp / .h — abstract VK_* key codes.
disco-io/src/command_sender.cpp / udp_receiver.cpp — POSIX sockets.
disco-io/tests/ — POSIX test helpers.
src/audio/audio_input.cpp / audio_output.cpp / voice_manager.cpp — implement device selection.
Packaging

DiscoInstaller/CMakeLists.txt — disable on Linux.
Add flatpak/org.disco.DiscoFlightAssistant.yml.
Update cmake/install_config.cmake for Linux CPack generators.
5. Proton/Flatpak UDP Assumptions to Test Early

Before committing to full voice work, verify:

Proton→Host UDP: Start DCS under Proton-GE, run a simple Python UDP listener on host 127.0.0.1:7779, and confirm DCS telemetry arrives.
Host→Proton UDP: Send a PING\n from host to 127.0.0.1:7780 and confirm DCS Lua logs it.
Flatpak→Host UDP: Run the same test inside a Flatpak sandbox with --share=network.
Flatpak audio: Confirm parec/paplay work inside a Flatpak with --socket=pulseaudio.
If loopback does not work, we will fall back to binding Disco to the LAN IP and pointing DCS at that IP via DISCO_IN_HOST/DISCO_OUT_HOST in DiscoExport.lua.

6. First Concrete Milestone I Recommend

Start with Phase 1: Linux GUI + Core Compile in a toolbox.

Why this order:

It proves the biggest risk (wxGTK + GUI) first.
It gives you a visual app you can launch on Bazzite immediately.
Voice and DCS networking are separable and can be layered on top.
The first PR would include:

Linux CMake presets.
wxGTK discovery in CMake.
Guarding Windows-only libs.
DiscoApp.cpp __argc/__argv fix.
MainFrame.cpp file-based icon.
A README_LINUX.md with toolbox setup instructions.
