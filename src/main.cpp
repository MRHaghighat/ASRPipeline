#include "../src/config.hpp"
#include "../src/model.hpp"
#include "../src/vad.hpp"
#include "../src/extractor.hpp"
#include "../src/decoder.hpp"
#include "../src/pipeline.hpp"
#include "../src/capture.hpp"

#include <iostream>
#include <csignal>
#include <atomic>
#include <thread>
#include <chrono>

std::atomic<bool> running{true};

void signalHandler(int) {
    running = false;
}

int main() {
    std::signal(SIGINT, signalHandler);
    try {
        auto config = std::make_shared<const Config>(Config{});
        ASRPipeline pipeline(config);
        AudioCapture capture(config);
        capture.start([&pipeline](std::vector<float> chunk) {
            auto result = pipeline.Process(chunk);
            if (result && !result->empty()) {
                // Print transcription with timestamp
                std::cout << "[ASR] " << *result << "\n";
                std::cout.flush();   // ensure immediate display
            }
        });

        while (running) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }

        capture.stop();

    } catch (const std::exception& e) {
        std::cerr << "[ERROR] " << e.what() << std::endl;
        return 1;
    }

    return 0;
}