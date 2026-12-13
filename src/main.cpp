#include "CameraController.hpp"
#include "EdsdkError.hpp"

#include <windows.h>

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <exception>
#include <iostream>
#include <string>

namespace {

// Canon EOS cameras cap a single clip at 29 min 59 s (1799 s). Restart slightly
// early so we never rely on the camera's own hard stop.
constexpr long kHardLimitSeconds = 30 * 60 - 1;
constexpr long kDefaultSegmentSeconds = 29 * 60;  // 29:00, a safe margin
constexpr long kMinSegmentSeconds = 5;
constexpr long kMaxSegmentSeconds = kHardLimitSeconds - 4;  // stay under 29:59

std::atomic<bool> g_cancelled{false};

BOOL WINAPI consoleCtrlHandler(DWORD signalType) {
    switch (signalType) {
        case CTRL_C_EVENT:
        case CTRL_BREAK_EVENT:
        case CTRL_CLOSE_EVENT:
        case CTRL_LOGOFF_EVENT:
        case CTRL_SHUTDOWN_EVENT:
            g_cancelled.store(true);
            std::cout << "\nStopping after the current segment..." << std::endl;
            return TRUE;
        default:
            return FALSE;
    }
}

long parseSegmentSeconds(int argc, char** argv) {
    if (argc < 2) {
        return kDefaultSegmentSeconds;
    }

    char* end = nullptr;
    const long value = std::strtol(argv[1], &end, 10);
    if (end == argv[1] || *end != '\0' || value <= 0) {
        std::cerr << "Ignoring invalid segment length \"" << argv[1]
                  << "\"; using the default." << std::endl;
        return kDefaultSegmentSeconds;
    }

    if (value < kMinSegmentSeconds) {
        return kMinSegmentSeconds;
    }
    if (value > kMaxSegmentSeconds) {
        std::cerr << "Clamping segment length to " << kMaxSegmentSeconds
                  << " s to stay under the camera's 29:59 limit." << std::endl;
        return kMaxSegmentSeconds;
    }
    return value;
}

}  // namespace

int main(int argc, char** argv) {
    const long segmentSeconds = parseSegmentSeconds(argc, argv);

    if (!SetConsoleCtrlHandler(consoleCtrlHandler, TRUE)) {
        std::cerr << "Warning: could not install the Ctrl+C handler; press Ctrl+C twice "
                     "to force-quit if needed."
                  << std::endl;
    }

    std::cout << "Canon EOS continuous movie recorder\n"
              << "-----------------------------------\n"
              << "Segment length : " << (segmentSeconds / 60) << " min "
              << (segmentSeconds % 60) << " s\n"
              << "Each segment is saved as a separate clip on the camera's card.\n"
              << "A short gap between segments is unavoidable while the camera writes\n"
              << "each file. Press Ctrl+C to stop.\n"
              << std::endl;

    try {
        canonrec::CameraController camera;

        std::cout << "Initializing EDSDK..." << std::endl;
        camera.initialize();

        std::cout << "Connecting to camera..." << std::endl;
        camera.connectFirstCamera();

        std::cout << "Configuring camera for in-card movie recording..." << std::endl;
        camera.prepareForMovie();

        std::cout << "Starting continuous recording." << std::endl;
        camera.runRecordingLoop(std::chrono::seconds(segmentSeconds), g_cancelled);
    } catch (const canonrec::EdsdkException& ex) {
        std::cerr << "\nError: " << ex.what() << std::endl;
        return EXIT_FAILURE;
    } catch (const std::exception& ex) {
        std::cerr << "\nUnexpected error: " << ex.what() << std::endl;
        return EXIT_FAILURE;
    }

    std::cout << "Done." << std::endl;
    return EXIT_SUCCESS;
}
