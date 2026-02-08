// JesterVoiceControlSystem.cpp : Defines the entry point for the application.
//

#include "JesterVoiceControlSystem.h"
#include "src/core/application.h"
#include <iostream>

using namespace std;

int main(int argc, char** argv)
{
	try {
		jester::Application app(argc, argv);

		if (!app.Initialize()) {
			std::cerr << "Failed to initialize Jester Voice Control System\n";
			return 1;
		}

		return app.Run();
	}
	catch (const std::exception& e) {
		std::cerr << "Fatal error: " << e.what() << "\n";
		return 1;
	}
	catch (...) {
		std::cerr << "Fatal error: Unknown exception\n";
		return 1;
	}
}
