#pragma once
#include <string>
#include <vector>
#include <memory>

class TorchPredictor {
public:
    explicit TorchPredictor(const std::string& model_path);
    ~TorchPredictor();

    // Disallow copying to maintain strict ownership
    TorchPredictor(const TorchPredictor&) = delete;
    TorchPredictor& operator=(const TorchPredictor&) = delete;

    // Support moving
    TorchPredictor(TorchPredictor&&) noexcept;
    TorchPredictor& operator=(TorchPredictor&&) noexcept;

    // Runs a forward pass on the 10 order book L2 features
    // Returns the predicted return score
    [[nodiscard]] double predict(const std::vector<float>& features);

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};
