#include <atomic>
#include <csignal>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>

#include "voca.hpp"

namespace {
std::atomic<bool> g_stop{false};
void handleSignal(int) { g_stop = true; }

constexpr const char* kColorReset = "\033[0m";
constexpr const char* kColorWake = "\033[35m";      // magenta
constexpr const char* kColorSleep = "\033[33m";     // yellow
constexpr const char* kColorInterrupt = "\033[31m"; // red
constexpr const char* kColorTranscript = "\033[32m"; // green
constexpr const char* kColorDim = "\033[90m";       // gray

void printHelp() {
    std::cout << kColorDim
              << "\nCommands (type then Enter):\n"
                 "  p        toggle 'busy' - simulates TTS actively speaking. While busy,\n"
                 "           only the interrupt phrases (\"stop talking\"/\"stop speaking\"/\n"
                 "           \"stop now\") do anything - everything else is ignored, same as\n"
                 "           Voca being paused while olli's TTS is speaking.\n"
                 "  w / s    force awake / asleep directly (bypasses wake-word detection)\n"
                 "  <Enter>  show current status\n"
                 "  q        quit\n\n"
                 "Otherwise: just talk. Try \"hey voca\" to wake it, \"sleep voca\" or\n"
                 "\"stop listening\" to put it back to sleep, or anything else - free-form\n"
                 "speech gets printed as a transcript so you can judge accuracy directly.\n"
              << kColorReset << std::endl;
}

void printStatus(const Voca& voca) {
    std::cout << kColorDim << "[status] awake=" << (voca.isAwake() ? "yes" : "no")
              << "  busy=" << (voca.isBusy() ? "yes" : "no") << kColorReset << std::endl;
}
} // namespace

int main(int argc, char** argv) {
    std::filesystem::path modelPath =
        std::filesystem::path(__FILE__).parent_path().parent_path() / "models" / "ggml-small.en.bin";
    if (argc > 1) modelPath = argv[1];

    if (!std::filesystem::exists(modelPath)) {
        std::cerr << "voca_demo: model not found at " << modelPath << "\n";
        std::cerr << "Run models/fetch-model.sh first, or pass a model path as argv[1].\n";
        return 1;
    }

    Voca::Callbacks callbacks;
    callbacks.onWake = [](const std::string& trigger) {
        std::cout << "\n"
                  << kColorWake << "[WAKE]" << kColorReset << " triggered by: '" << trigger << "'"
                  << std::endl;
    };
    callbacks.onSleep = []() { std::cout << "\n" << kColorSleep << "[SLEEP]" << kColorReset << std::endl; };
    callbacks.onInterrupt = [](const std::string& text) {
        std::cout << "\n" << kColorInterrupt << "[INTERRUPT]" << kColorReset << " " << text << std::endl;
    };
    callbacks.onTranscript = [](const std::string& text) {
        std::cout << "\n" << kColorTranscript << ">>" << kColorReset << " " << text << std::endl;
    };

    Voca voca(modelPath.string(), callbacks);
    std::cout << "voca_demo - loading model (" << modelPath << ")..." << std::endl;
    if (!voca.start()) {
        std::cerr << "voca_demo: failed to start\n";
        return 1;
    }

    std::signal(SIGINT, handleSignal);
    std::signal(SIGTERM, handleSignal);
    std::cout << "Listening." << std::endl;
    printHelp();

    std::string line;
    while (!g_stop.load() && std::getline(std::cin, line)) {
        if (line == "q" || line == "quit") {
            break;
        } else if (line == "p") {
            if (voca.isBusy()) {
                voca.resume();
                std::cout << kColorDim << "[resumed - no longer busy]" << kColorReset << std::endl;
            } else {
                voca.pause();
                std::cout << kColorDim
                          << "[paused - simulating TTS speaking; try \"stop talking\"]" << kColorReset
                          << std::endl;
            }
        } else if (line == "w") {
            voca.wake();
            std::cout << kColorDim << "[forced awake]" << kColorReset << std::endl;
        } else if (line == "s") {
            voca.sleep();
            std::cout << kColorDim << "[forced asleep]" << kColorReset << std::endl;
        } else if (line == "h" || line == "help") {
            printHelp();
        } else {
            printStatus(voca);
        }
    }

    std::cout << "\nStopping...\n";
    voca.stop();
    return 0;
}
