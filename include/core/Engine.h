#pragma once
#include <string>
#include <vector>
#include "core/Types.h"
#include "core/OrderBook.h"
#include "io/MmapReader.h"
#include "ml/TorchPredictor.h"
#include "utils/MemoryPool.h"

class Engine {
public:
    Engine(MmapReader& reader, TorchPredictor& predictor, const std::string& symbol);
    ~Engine();

    // Runs the backtesting simulation
    // Writes step-by-step logs (PnL, position, signals, latencies) to `output_csv_path`
    bool run(const std::string& output_csv_path);

    // Prints benchmark results and execution metrics to stdout
    void print_summary() const;

private:
    void process_tick(const Tick& tick, uint64_t tick_index, std::vector<Trade>& matched_trades);
    void evaluate_signals(const Tick& tick, std::vector<Trade>& out_trades);
    
    // Feature extraction helper
    std::vector<float> extract_features(const Tick& tick) const;

    MmapReader& m_reader;
    TorchPredictor& m_predictor;
    OrderBook m_order_book;
    MemoryPool<Order> m_order_pool;

    std::string m_symbol;
    
    // Trading state
    double m_cash = 1000000.0; // Start with $1M cash
    double m_position = 0.0;   // Position in asset quantity
    double m_realized_pnl = 0.0;
    double m_unrealized_pnl = 0.0;
    double m_total_equity = 1000000.0;
    double m_peak_equity = 1000000.0;
    double m_max_drawdown = 0.0;

    uint64_t m_order_id_counter = 0;
    std::vector<Trade> m_all_trades;

    std::vector<Order*> m_pending_orders;

    // Latency tracking (in nanoseconds)
    std::vector<uint64_t> m_tick_processing_latencies;
    std::vector<uint64_t> m_inference_latencies;
    
    // System limits
    static constexpr double MAX_POSITION_LIMIT = 5.0; // Max 5 units long or short
    static constexpr double ORDER_SIZE = 1.0;
    static constexpr double SIGNAL_THRESHOLD = 0.0001; // Predicted 0.01% return
    static constexpr uint64_t SIGNAL_DELAY_NS = 35000; // 35 μs execution routing delay simulation
    static constexpr size_t WARMUP_TICKS = 1000;        // Cache warming phase ticks count
};
