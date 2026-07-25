// DiscoFlightAssistant.cpp
//
// When wxWidgets IS available the real entry point is in src/ui/DiscoApp.cpp
// via wxIMPLEMENT_APP(DiscoApp).
//
// When wxWidgets has NOT been built yet (DISCO_NO_WX is defined by CMake),
// this fallback console entry point keeps the project linkable so that all
// non-UI subsystems can still be developed and tested.
// Run scripts/setup_wxwidgets.ps1 to enable the full wxWidgets build.

#include "DiscoFlightAssistant.h"

#ifdef DISCO_NO_WX

#include "src/core/application.h"
#include <iostream>
#include <vector>
#include <string>

int main(int argc, char** argv) {
    try {
        std::vector<std::string> args(argv, argv + argc);
        disco::Application app(args);

        if (!app.Initialize()) {
            std::cerr << "[Disco] Fallback mode: failed to initialize.\n"
                      << "        Ensure wxWidgets is available and rebuild with DISCO_BUILD_UI=ON.\n";
            return 1;
        }

        return app.Run();
    }
    catch (const std::exception& e) {
        std::cerr << "Fatal error: " << e.what() << "\n";
        return 1;
    }
    catch (...) {
        std::cerr << "Fatal error: unknown exception\n";
        return 1;
    }
}

#endif // DISCO_NO_WX
