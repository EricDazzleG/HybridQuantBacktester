import os
import torch
from train_model import SentimentNet

def main():
    weights_path = "models/sentiment_net.weights"
    target_path = "models/sentiment_net.pt"
    
    if not os.path.exists(weights_path):
        print(f"Weights file {weights_path} not found. Run train_model.py first.")
        return
        
    print("Loading model weights and initializing SentimentNet...")
    model = SentimentNet()
    model.load_state_dict(torch.load(weights_path))
    model.eval()
    
    print("Tracing model with representative input shape (1, 10) for TorchScript compilation...")
    # Representative input: 1 batch size, 10 feature dimensions
    example_input = torch.randn(1, 10)
    
    # Trace the model
    traced_module = torch.jit.trace(model, example_input)
    
    # Save the TorchScript model
    os.makedirs(os.path.dirname(target_path), exist_ok=True)
    traced_module.save(target_path)
    print(f"TorchScript model successfully saved to {target_path}")

if __name__ == "__main__":
    main()
