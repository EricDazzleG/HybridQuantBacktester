#include "ml/TorchPredictor.h"
#include <torch/script.h>
#include <torch/torch.h>
#include <iostream>
#include <stdexcept>

// The private implementation structure containing actual LibTorch types
struct TorchPredictor::Impl {
    torch::jit::script::Module m_module;
};

TorchPredictor::TorchPredictor(const std::string& model_path)
    : m_impl(std::make_unique<Impl>())
{
    try {
        // Load the TorchScript model
        m_impl->m_module = torch::jit::load(model_path);
        m_impl->m_module.eval(); // Ensure eval mode
    } catch (const c10::Error& e) {
        throw std::runtime_error("Failed to load TorchScript model from " + model_path + ": " + e.what());
    }
}

TorchPredictor::~TorchPredictor() = default;

// Move constructor
TorchPredictor::TorchPredictor(TorchPredictor&&) noexcept = default;

// Move assignment
TorchPredictor& TorchPredictor::operator=(TorchPredictor&&) noexcept = default;

double TorchPredictor::predict(const std::vector<float>& features) {
    if (features.size() != 10) {
        throw std::invalid_argument("TorchPredictor expects exactly 10 features, got " + std::to_string(features.size()));
    }

    try {
        // Zero-copy tensor creation using torch::from_blob
        // We cast away constness because from_blob takes a non-const pointer, 
        // but since we only do a forward pass, the underlying memory is not modified.
        torch::Tensor tensor = torch::from_blob(
            const_cast<float*>(features.data()), 
            {1, 10}, 
            torch::kFloat32
        );

        // Run the forward pass
        std::vector<torch::jit::IValue> inputs;
        inputs.push_back(tensor);
        
        torch::Tensor output = m_impl->m_module.forward(inputs).toTensor();
        
        // Return output value
        return static_cast<double>(output.item<float>());
    } catch (const std::exception& e) {
        std::cerr << "Inference error: " << e.what() << std::endl;
        return 0.0;
    }
}
