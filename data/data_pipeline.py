import os
import struct
import numpy as np
import pandas as pd

# Define the C++ packed struct layout
# struct Tick {
#     uint64_t timestamp;      // Q
#     char symbol[8];          // 8s
#     double bid_price[5];     // 5d
#     double bid_volume[5];    // 5d
#     double ask_price[5];     // 5d
#     double ask_volume[5];    // 5d
#     double last_trade_price; // d
#     double last_trade_volume;// d
#     uint64_t sequence_id;    // Q
# }
STRUCT_FORMAT = "<Q8s5d5d5d5dddQ56x"
TICK_SIZE = struct.calcsize(STRUCT_FORMAT)

def generate_synthetic_data(num_ticks=20000, symbol="BTCUSDT"):
    print(f"Generating {num_ticks} synthetic L2 ticks for {symbol}...")
    np.random.seed(42)
    
    # Base parameters
    mid_price = 50000.0
    tick_size = 0.5
    timestamps = np.arange(1680000000000000000, 1680000000000000000 + num_ticks * 100000000, 100000000, dtype=np.uint64)
    
    ticks_data = []
    
    # State variables for a simple mean-reverting trend with state-dependent imbalance
    trend = 0.0
    for i in range(num_ticks):
        # Random walk for mid-price with momentum
        trend = 0.95 * trend + 0.05 * np.random.normal(0, 1)
        price_change = trend * tick_size * 2 + np.random.choice([-tick_size, 0, tick_size], p=[0.25, 0.5, 0.25])
        mid_price = round((mid_price + price_change) / tick_size) * tick_size
        
        # Calculate bid/ask spread
        spread = tick_size * np.random.choice([1, 2, 3], p=[0.7, 0.2, 0.1])
        
        bid_0 = mid_price - spread / 2.0
        ask_0 = mid_price + spread / 2.0
        
        # Top 5 levels
        bid_prices = [bid_0 - k * tick_size for k in range(5)]
        ask_prices = [ask_0 + k * tick_size for k in range(5)]
        
        # Introduce a predictive signal in volumes
        # If trend is positive, bids are deeper/larger; if negative, asks are deeper/larger
        vol_noise = np.random.exponential(5.0, size=5)
        if trend > 0.3:
            bid_vols = (np.random.exponential(15.0, size=5) + 5.0).tolist()
            ask_vols = (np.random.exponential(5.0, size=5) + 1.0).tolist()
        elif trend < -0.3:
            bid_vols = (np.random.exponential(5.0, size=5) + 1.0).tolist()
            ask_vols = (np.random.exponential(15.0, size=5) + 5.0).tolist()
        else:
            bid_vols = (np.random.exponential(10.0, size=5) + 2.0).tolist()
            ask_vols = (np.random.exponential(10.0, size=5) + 2.0).tolist()
            
        # Round volumes
        bid_vols = [round(v, 2) for v in bid_vols]
        ask_vols = [round(v, 2) for v in ask_vols]
        
        # Simulate last trade
        is_trade = np.random.rand() < 0.3
        last_trade_price = 0.0
        last_trade_volume = 0.0
        if is_trade:
            # Trade occurs at either best bid or ask
            side = np.random.choice(["buy", "sell"])
            last_trade_price = ask_prices[0] if side == "buy" else bid_prices[0]
            last_trade_volume = round(np.random.exponential(1.5) + 0.1, 2)
            
        tick_record = {
            "timestamp": int(timestamps[i]),
            "symbol": symbol.encode('utf-8')[:8].ljust(8, b'\x00'),
            "bid_prices": bid_prices,
            "bid_volumes": bid_vols,
            "ask_prices": ask_prices,
            "ask_volumes": ask_vols,
            "last_trade_price": last_trade_price,
            "last_trade_volume": last_trade_volume,
            "sequence_id": int(i)
        }
        ticks_data.append(tick_record)
        
    return ticks_data

def save_to_csv(ticks, filepath):
    # Flatten structure for CSV/training convenience
    flat_data = []
    for t in ticks:
        row = {
            "timestamp": t["timestamp"],
            "symbol": t["symbol"].decode('utf-8').strip('\x00'),
            "last_trade_price": t["last_trade_price"],
            "last_trade_volume": t["last_trade_volume"],
            "sequence_id": t["sequence_id"]
        }
        for k in range(5):
            row[f"bid_price_{k}"] = t["bid_prices"][k]
            row[f"bid_volume_{k}"] = t["bid_volumes"][k]
            row[f"ask_price_{k}"] = t["ask_prices"][k]
            row[f"ask_volume_{k}"] = t["ask_volumes"][k]
        flat_data.append(row)
        
    df = pd.DataFrame(flat_data)
    df.to_csv(filepath, index=False)
    print(f"Saved CSV data to {filepath}")

def save_to_binary(ticks, filepath):
    os.makedirs(os.path.dirname(filepath), exist_ok=True)
    with open(filepath, "wb") as f:
        for t in ticks:
            # Pack according to struct layout
            packed = struct.pack(
                STRUCT_FORMAT,
                t["timestamp"],
                t["symbol"],
                *t["bid_prices"],
                *t["bid_volumes"],
                *t["ask_prices"],
                *t["ask_volumes"],
                t["last_trade_price"],
                t["last_trade_volume"],
                t["sequence_id"]
            )
            f.write(packed)
    print(f"Saved packed binary data to {filepath} ({len(ticks)} records, {len(ticks)*TICK_SIZE} bytes)")

def main():
    raw_csv = "data/raw/history.csv"
    processed_bin = "data/processed/history.bin"
    
    os.makedirs("data/raw", exist_ok=True)
    os.makedirs("data/processed", exist_ok=True)
    
    ticks = generate_synthetic_data(30000)
    save_to_csv(ticks, raw_csv)
    save_to_binary(ticks, processed_bin)

if __name__ == "__main__":
    main()
