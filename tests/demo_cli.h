#pragma once

#include <string>
#include <iostream>
#include <chrono>
#include <algorithm>

struct DemoCliOptions {
    bool showHelp = false;
    bool nonInteractive = false;
    int timeoutSeconds = 0; // 0 = no timeout
};

inline DemoCliOptions ParseDemoCliArgs(int argc, char** argv) {
    DemoCliOptions opts;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--help" || arg == "-h") {
            opts.showHelp = true;
        } else if (arg == "--non-interactive") {
            opts.nonInteractive = true;
        } else if (arg == "--timeout" && i + 1 < argc) {
            opts.timeoutSeconds = (std::max)(0, std::stoi(argv[++i]));
        }
    }
    return opts;
}

inline void PrintDemoCliHelp(const char* exeName, const char* description) {
    std::cout << description << "\n\n";
    std::cout << "Usage: " << exeName << " [options]\n";
    std::cout << "Options:\n";
    std::cout << "  --help, -h         Show this help\n";
    std::cout << "  --non-interactive  Run deterministic smoke path and exit\n";
    std::cout << "  --timeout <sec>    Max runtime for interactive loops\n";
}

inline bool TimedOut(const DemoCliOptions& opts,
                     const std::chrono::steady_clock::time_point& start) {
    if (opts.timeoutSeconds <= 0) return false;
    return std::chrono::steady_clock::now() - start >= std::chrono::seconds(opts.timeoutSeconds);
}
