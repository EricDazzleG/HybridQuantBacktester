import os
import pandas as pd
import numpy as np
import torch
import torch.nn as nn
import torch.optim as optim

class SentimentNet(nn.Module):
    def __init__(self, input_dim=10, hidden_dim=16):
        super(SentimentNet, self).__init__()
        self.net = nn.Sequential(
            nn.Linear(input_dim, hidden_dim),
            nn.SiLU(),
            nn.Linear(hidden_dim, hidden_dim),
            nn.SiLU(),
            nn.Linear(hidden_dim, 1) # Output represents predicted return
        )
        
    def forward(self, x):
        return self.net(x)

def extract_features(df):
    # Construct 10 stationary L2 features
    features = []
    
    bid_p0 = df["bid_price_0"].values
    ask_p0 = df["ask_price_0"].values
    mid_price = (bid_p0 + ask_p0) / 2.0
    
    # 1. Normalized Spread
    spread = (ask_p0 - bid_p0) / bid_p0
    features.append(spread)
    
    # 2-6. Imbalances at 5 levels
    for k in range(5):
        bid_vol = df[f"bid_volume_{k}"].values
        ask_vol = df[f"ask_volume_{k}"].values
        imbalance = (bid_vol - ask_vol) / (bid_vol + ask_vol + 1e-6)
        features.append(imbalance)
        
    # 7. Spread at level 2
    spread_2 = (df["ask_price_2"].values - df["bid_price_2"].values) / bid_p0
    features.append(spread_2)
    
    # 8. Total Volume Imbalance
    total_bid_vol = sum(df[f"bid_volume_{k}"].values for k in range(5))
    total_ask_vol = sum(df[f"ask_volume_{k}"].values for k in range(5))
    total_imbalance = (total_bid_vol - total_ask_vol) / (total_bid_vol + total_ask_vol + 1e-6)
    features.append(total_imbalance)
    
    # 9. Micro-price deviation
    bid_vol_0 = df["bid_volume_0"].values
    ask_vol_0 = df["ask_volume_0"].values
    micro_price = (bid_vol_0 * ask_p0 + ask_vol_0 * bid_p0) / (bid_vol_0 + ask_vol_0 + 1e-6)
    micro_deviation = (micro_price - mid_price) / mid_price
    features.append(micro_deviation)
    
    # 10. Spread acceleration (level 0 to level 4 comparison)
    spread_4 = (df["ask_price_4"].values - df["bid_price_4"].values) / bid_p0
    spread_diff = spread_4 - spread
    features.append(spread_diff)
    
    # Stack features to shape (N, 10)
    X = np.column_stack(features)
    
    # Targets: Future 10-tick price change (normalized return)
    # y_t = (mid_{t+10} - mid_t) / mid_t
    future_mid = np.roll(mid_price, -10)
    y = (future_mid - mid_price) / mid_price
    
    # Clip last 10 elements since they rolled over
    X = X[:-10]
    y = y[:-10]
    
    return X, y

def main():
    csv_path = "data/raw/history.csv"
    if not os.path.exists(csv_path):
        print(f"Data file {csv_path} not found. Run data_pipeline.py first.")
        return
        
    df = pd.read_csv(csv_path)
    X, y = extract_features(df)
    
    # Convert to Tensors
    X_tensor = torch.tensor(X, dtype=torch.float32)
    y_tensor = torch.tensor(y, dtype=torch.float32).unsqueeze(1)
    
    # Split train/val (80/20)
    split = int(0.8 * len(X))
    X_train, X_val = X_tensor[:split], X_tensor[split:]
    y_train, y_val = y_tensor[:split], y_tensor[split:]
    
    # Model, Optimizer, Loss
    model = SentimentNet()
    optimizer = optim.Adam(model.parameters(), lr=0.005)
    criterion = nn.MSELoss()
    
    # Train Loop
    print("Training neural network model on L2 book imbalance features...")
    epochs = 20
    batch_size = 128
    
    for epoch in range(epochs):
        model.train()
        permutation = torch.randperm(X_train.size(0))
        epoch_loss = 0.0
        
        for i in range(0, X_train.size(0), batch_size):
            indices = permutation[i:i+batch_size]
            batch_x, batch_y = X_train[indices], y_train[indices]
            
            optimizer.zero_grad()
            predictions = model(batch_x)
            loss = criterion(predictions, batch_y)
            loss.backward()
            optimizer.step()
            
            epoch_loss += loss.item() * len(indices)
            
        epoch_loss /= X_train.size(0)
        
        # Validation loss
        model.eval()
        with torch.no_grad():
            val_preds = model(X_val)
            val_loss = criterion(val_preds, y_val).item()
            
        print(f"Epoch {epoch+1:02d}/{epochs:02d} | Train MSE: {epoch_loss:.8f} | Val MSE: {val_loss:.8f}")
        
    # Save the PyTorch weights
    os.makedirs("models", exist_ok=True)
    torch.save(model.state_dict(), "models/sentiment_net.weights")
    print("Model weights saved to models/sentiment_net.weights")

if __name__ == "__main__":
    main()
