#include <iostream>
#include <string>
#include <vector>
#include "utils/Logger.h"
#include "io/MmapReader.h"
#include "ml/TorchPredictor.h"
#include "core/Engine.h"

void print_usage() {
    std::cout << "Usage: backtester --data <path_to_binary_data> --model <path_to_torchscript_model>\n";
}

int main(int argc, char* argv[]) {
    std::string data_path = "";
    std::string model_path = "";

    // Simple command line parsing
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--data" && i + 1 < argc) {
            data_path = argv[++i];
        } else if (arg == "--model" && i + 1 < argc) {
            model_path = argv[++i];
        }
    }

    if (data_path.empty() || model_path.empty()) {
        print_usage();
        return 1;
    }

    // Initialize async, lock-free logger
    Logger::instance().init("backtest.log");
    Logger::instance().info("System initializing...");

    try {
        // 1. Zero-copy binary file mapping
        MmapReader reader;
        Logger::instance().info("Mapping binary data file: " + data_path);
        if (!reader.open(data_path)) {
            Logger::instance().error("Failed to open binary data: " + data_path);
            Logger::instance().shutdown();
            return 1;
        }
        Logger::instance().info("Memory mapped " + std::to_string(reader.size()) + " ticks successfully.");

        // 2. Load TorchScript Model
        Logger::instance().info("Loading TorchScript model: " + model_path);
        TorchPredictor predictor(model_path);
        Logger::instance().info("Model loaded successfully.");

        // 3. Setup Engine and Run
        Engine engine(reader, predictor, "BTCUSDT");
        if (!engine.run("data/processed/backtest_results.csv")) {
            Logger::instance().error("Backtest execution failed.");
            Logger::instance().shutdown();
            return 1;
        }

        // 4. Output Summary
        engine.print_summary();

    } catch (const std::exception& e) {
        Logger::instance().error("Fatal Error: " + std::string(e.what()));
        std::cerr << "Fatal Exception: " << e.what() << std::endl;
        Logger::instance().shutdown();
        return 1;
    }

    // Gracefully shutdown logging thread
    Logger::instance().info("Backtester execution complete. Cleaning up...");
    Logger::instance().shutdown();
    return 0;
}
