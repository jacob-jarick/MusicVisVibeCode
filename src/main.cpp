#include <iostream>
#include <string>
#include "audio/AudioEngine.h"
#include "rendering/Renderer.h"

int main(int argc, char* argv[]) {
    std::cout << "MusicVisVibeCode Starting..." << std::endl;

    // Parse CLI arguments
    int startVis = -1; // -1 = default (Spectrum)
    float timeoutSeconds = 0.0f; // 0 = no timeout
    float snapshotSeconds = 0.0f; // 0 = no snapshot

    for (int i = 1; i < argc; i++) {
        std::string arg = argv[i];
        if (arg == "--timeout" || arg == "-t") {
            if (i + 1 < argc) {
                timeoutSeconds = std::stof(argv[i + 1]);
                std::cout << "Will exit after " << timeoutSeconds << " seconds" << std::endl;
                i++; // Skip next arg
            }
        } else if (arg == "--snapshot" || arg == "-s") {
            if (i + 1 < argc) {
                snapshotSeconds = std::stof(argv[i + 1]);
                std::cout << "Will take snapshot after " << snapshotSeconds << " seconds" << std::endl;
                i++; // Skip next arg
            }
        } else if (arg == "--vis" || arg == "-v") {
            if (i + 1 < argc) {
                std::string visName = argv[i + 1];
                if (visName == "spectrum" || visName == "0") {
                    startVis = 0;
                    std::cout << "Starting with Spectrum visualization" << std::endl;
                } else if (visName == "linefader" || visName == "lf" || visName == "1") {
                    startVis = 1;
                    std::cout << "Starting with LineFader visualization" << std::endl;
                } else if (visName == "spectrum2" || visName == "s2" || visName == "2") {
                    startVis = 2;
                    std::cout << "Starting with Spectrum2 visualization" << std::endl;
                } else if (visName == "circle" || visName == "3") {
                    startVis = 3;
                    std::cout << "Starting with Circle visualization" << std::endl;
                } else if (visName == "outrun" || visName == "or" || visName == "4") {
                    startVis = 4;
                    std::cout << "Starting with OutRun visualization" << std::endl;
                } else if (visName == "lineracer" || visName == "lr" || visName == "5") {
                    startVis = 5;
                    std::cout << "Starting with LineRacer visualization" << std::endl;
                } else {
                    std::cout << "Unknown visualization: " << visName << std::endl;
                    std::cout << "Available: spectrum (0), linefader/lf (1), spectrum2/s2 (2), circle (3), outrun/or (4), lineracer/lr (5)" << std::endl;
                }
                i++; // Skip next arg
            }
        } else if (arg == "--help" || arg == "-h") {
            std::cout << "Usage: MusicVisVibeCode [options]" << std::endl;
            std::cout << "  --vis, -v <name>      Start with specific visualization" << std::endl;
            std::cout << "                        Options: spectrum (0), linefader/lf (1), spectrum2/s2 (2), circle (3), outrun/or (4), lineracer/lr (5)" << std::endl;
            std::cout << "  --timeout, -t <sec>   Exit after N seconds (for testing)" << std::endl;
            std::cout << "  --snapshot, -s <sec>  Take screenshot after N seconds (saved to snapshot.png)" << std::endl;
            std::cout << "\nControls:" << std::endl;
            std::cout << "  F1: Toggle Help" << std::endl;
            std::cout << "  F2: Toggle Info" << std::endl;
            std::cout << "  F3: Toggle Clock" << std::endl;
            std::cout << "  F4: Disable Menu" << std::endl;
            std::cout << "  F5: Random Vis" << std::endl;
            std::cout << "  F6: Toggle Background" << std::endl;
            std::cout << "  F7/F8: Previous/Next Background" << std::endl;
            std::cout << "  F9: Random Background" << std::endl;
            std::cout << "  F11: Toggle Fullscreen" << std::endl;
            std::cout << "  F12: Screenshot to Clipboard" << std::endl;
            std::cout << "  CTRL+D: Reset All Settings" << std::endl;
            std::cout << "  1-6: Jump to Vis" << std::endl;
            std::cout << "  Left/Right: Switch visualization" << std::endl;
            std::cout << "  ESC: Quit" << std::endl;
            return 0;
        }
    }

    AudioEngine audioEngine;
    if (!audioEngine.Initialize()) {
        std::cerr << "Failed to initialize Audio Engine!" << std::endl;
        return -1;
    }

    Renderer renderer(audioEngine);
    if (!renderer.Initialize(GetModuleHandle(NULL), 1280, 720, startVis)) {
        std::cerr << "Failed to initialize Renderer!" << std::endl;
        return -1;
    }

    renderer.Run(timeoutSeconds, snapshotSeconds);

    return 0;
}
