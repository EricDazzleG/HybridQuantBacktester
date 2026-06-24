#include <gtest/gtest.h>
#include "ml/TorchPredictor.h"
#include <fstream>
#include <vector>

TEST(TorchInferenceTest, RunMockInference) {
    std::string model_path = "../models/sentiment_net.pt";
    
    // Check if model file exists before running test, fallback to root path
    std::ifstream f(model_path);
    if (!f.good()) {
        model_path = "models/sentiment_net.pt";
        f.open(model_path);
    }
    
    if (!f.good()) {
        std::cout << "[WARNING] Model file sentiment_net.pt not found. Skipping inference test." << std::endl;
        GTEST_SKIP();
    }
    
    // Load predictor
    TorchPredictor predictor(model_path);
    
    // Mock L2 book features (10 dimensions)
    std::vector<float> mock_features = {
        0.0001f,  // Spread
        0.1f,     // Imbalance level 0
        -0.2f,    // Imbalance level 1
        0.05f,    // Imbalance level 2
        -0.1f,    // Imbalance level 3
        0.3f,     // Imbalance level 4
        0.0005f,  // Spread level 2
        0.08f,    // Total volume imbalance
        0.00005f, // Micro-price deviation
        0.001f    // Spread acceleration
    };
    
    double score = 0.0;
    ASSERT_NO_THROW({
        score = predictor.predict(mock_features);
    });
    
    // Assert output score is a finite number (not NaN or Inf)
    EXPECT_TRUE(std::isfinite(score));
}
