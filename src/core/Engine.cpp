#include "core/Engine.h"
#include "utils/Logger.h"
#include <chrono>
#include <fstream>
#include <iostream>
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <cstring>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

Engine::Engine(MmapReader& reader, TorchPredictor& predictor, const std::string& symbol)
    : m_reader(reader)
    , m_predictor(predictor)
    , m_symbol(symbol)
{
    // Reserve memory to avoid reallocations during run
    m_tick_processing_latencies.reserve(m_reader.size());
    m_inference_latencies.reserve(m_reader.size());
}

Engine::~Engine() {
    // Clean up any remaining active orders
    const auto& active = m_order_book.active_orders();
    for (auto* order : active) {
        m_order_pool.deallocate(order);
    }
    // Clean up pending orders
    for (auto* order : m_pending_orders) {
        m_order_pool.deallocate(order);
    }
}

std::vector<float> Engine::extract_features(const Tick& tick) const {
    std::vector<float> features;
    features.reserve(10);

    double bid_p0 = tick.bid_price[0];
    double ask_p0 = tick.ask_price[0];
    double mid_price = (bid_p0 + ask_p0) / 2.0;

    // 1. Normalized Spread
    float spread = static_cast<float>((ask_p0 - bid_p0) / bid_p0);
    features.push_back(spread);

    // 2-6. Imbalances at 5 levels
    for (size_t k = 0; k < 5; ++k) {
        double bid_vol = tick.bid_volume[k];
        double ask_vol = tick.ask_volume[k];
        float imbalance = static_cast<float>((bid_vol - ask_vol) / (bid_vol + ask_vol + 1e-6));
        features.push_back(imbalance);
    }

    // 7. Spread at level 2
    float spread_2 = static_cast<float>((tick.ask_price[2] - tick.bid_price[2]) / bid_p0);
    features.push_back(spread_2);

    // 8. Total Volume Imbalance
    double total_bid_vol = 0.0;
    double total_ask_vol = 0.0;
    for (size_t k = 0; k < 5; ++k) {
        total_bid_vol += tick.bid_volume[k];
        total_ask_vol += tick.ask_volume[k];
    }
    float total_imbalance = static_cast<float>((total_bid_vol - total_ask_vol) / (total_bid_vol + total_ask_vol + 1e-6));
    features.push_back(total_imbalance);

    // 9. Micro-price deviation
    double micro_price = (tick.bid_volume[0] * ask_p0 + tick.ask_volume[0] * bid_p0) / (tick.bid_volume[0] + tick.ask_volume[0] + 1e-6);
    float micro_deviation = static_cast<float>((micro_price - mid_price) / mid_price);
    features.push_back(micro_deviation);

    // 10. Spread acceleration (level 0 to level 4 comparison)
    double spread_4 = (tick.ask_price[4] - tick.bid_price[4]) / bid_p0;
    float spread_diff = static_cast<float>(spread_4 - spread);
    features.push_back(spread_diff);

    return features;
}

bool Engine::run(const std::string& output_csv_path) {
    Logger::instance().info("Starting backtest execution for " + m_symbol + "...");
    
#ifdef _WIN32
    // Pin execution thread to CPU Core 1 to prevent OS scheduling context switches
    HANDLE thread = GetCurrentThread();
    DWORD_PTR mask = 1 << 1; // Pin to Core 1
    SetThreadAffinityMask(thread, mask);
    Logger::instance().info("Trading thread pinned to CPU Core 1.");
#endif

    std::ofstream csv(output_csv_path);
    if (!csv.is_open()) {
        Logger::instance().error("Failed to open output CSV log file: " + output_csv_path);
        return false;
    }

    // Write header
    csv << "timestamp,tick_index,mid_price,signal,position,cash,realized_pnl,unrealized_pnl,equity,latency_ns,inference_latency_ns\n";

    size_t total_ticks = m_reader.size();
    Logger::instance().info("Processing " + std::to_string(total_ticks) + " historical ticks...");

    for (size_t i = 0; i < total_ticks; ++i) {
        const Tick& tick = m_reader[i];

        auto t_start = std::chrono::high_resolution_clock::now();

        // 1. Promote pending orders whose execution time has arrived (simulating latency routing delay)
        auto pending_it = m_pending_orders.begin();
        while (pending_it != m_pending_orders.end()) {
            if ((*pending_it)->timestamp <= tick.timestamp) {
                m_order_book.submit_order(*pending_it);
                pending_it = m_pending_orders.erase(pending_it);
            } else {
                ++pending_it;
            }
        }

        // 2. Match active orders against the new tick
        std::vector<Trade> matched_trades;
        std::vector<Order*> completed_orders;
        m_order_book.match_orders(tick, matched_trades, completed_orders, tick.timestamp);

        // 3. Process filled trades and release memory pool
        for (const auto& trade : matched_trades) {
            if (trade.side == 'B') {
                m_cash -= trade.price * trade.volume;
                m_position += trade.volume;
            } else {
                m_cash += trade.price * trade.volume;
                m_position -= trade.volume;
            }
            m_all_trades.push_back(trade);
            
            std::string trade_log = "TRADE FILL: " + std::string(1, trade.side) + 
                                    " | Price: " + std::to_string(trade.price) + 
                                    " | Qty: " + std::to_string(trade.volume) + 
                                    " | Latency: " + std::to_string(trade.execution_latency_ns) + " ns";
            Logger::instance().info(trade_log);
        }

        for (auto* order : completed_orders) {
            m_order_pool.deallocate(order);
        }

        // 4. Extract features and evaluate model
        std::vector<float> features = extract_features(tick);
        
        auto t_inf_start = std::chrono::high_resolution_clock::now();
        double signal = m_predictor.predict(features);
        auto t_inf_end = std::chrono::high_resolution_clock::now();
        
        uint64_t inf_lat = std::chrono::duration_cast<std::chrono::nanoseconds>(t_inf_end - t_inf_start).count();

        // 5. Run strategy order placement logic
        double bid_p0 = tick.bid_price[0];
        double ask_p0 = tick.ask_price[0];
        double mid_price = (bid_p0 + ask_p0) / 2.0;

        // Check active and pending orders
        Order* active_buy = nullptr;
        Order* active_sell = nullptr;
        for (auto* o : m_order_book.active_orders()) {
            if (o->is_buy) active_buy = o;
            else active_sell = o;
        }

        Order* pending_buy = nullptr;
        Order* pending_sell = nullptr;
        for (auto* o : m_pending_orders) {
            if (o->is_buy) pending_buy = o;
            else pending_sell = o;
        }

        if (signal > SIGNAL_THRESHOLD && m_position < MAX_POSITION_LIMIT) {
            // Cancel active buy order if price moved
            if (active_buy != nullptr && std::abs(active_buy->price - bid_p0) > 1e-5) {
                m_order_book.cancel_order(active_buy->order_id);
                m_order_pool.deallocate(active_buy);
                active_buy = nullptr;
            }
            // Cancel pending buy order if price moved
            if (pending_buy != nullptr && std::abs(pending_buy->price - bid_p0) > 1e-5) {
                m_pending_orders.erase(std::remove(m_pending_orders.begin(), m_pending_orders.end(), pending_buy), m_pending_orders.end());
                m_order_pool.deallocate(pending_buy);
                pending_buy = nullptr;
            }
            // Place new buy order in pending queue (simulated routing delay)
            if (active_buy == nullptr && pending_buy == nullptr) {
                Order* order = m_order_pool.allocate();
                order->order_id = ++m_order_id_counter;
                std::strncpy(order->symbol, m_symbol.c_str(), 8);
                order->price = bid_p0;
                order->volume = ORDER_SIZE;
                order->is_buy = true;
                order->timestamp = tick.timestamp + SIGNAL_DELAY_NS; // Execute in future
                order->submission_tick_time = tick.timestamp;
                m_pending_orders.push_back(order);
            }
        } 
        else if (signal < -SIGNAL_THRESHOLD && m_position > -MAX_POSITION_LIMIT) {
            // Cancel active sell order if price moved
            if (active_sell != nullptr && std::abs(active_sell->price - ask_p0) > 1e-5) {
                m_order_book.cancel_order(active_sell->order_id);
                m_order_pool.deallocate(active_sell);
                active_sell = nullptr;
            }
            // Cancel pending sell order if price moved
            if (pending_sell != nullptr && std::abs(pending_sell->price - ask_p0) > 1e-5) {
                m_pending_orders.erase(std::remove(m_pending_orders.begin(), m_pending_orders.end(), pending_sell), m_pending_orders.end());
                m_order_pool.deallocate(pending_sell);
                pending_sell = nullptr;
            }
            // Place new sell order in pending queue (simulated routing delay)
            if (active_sell == nullptr && pending_sell == nullptr) {
                Order* order = m_order_pool.allocate();
                order->order_id = ++m_order_id_counter;
                std::strncpy(order->symbol, m_symbol.c_str(), 8);
                order->price = ask_p0;
                order->volume = ORDER_SIZE;
                order->is_buy = false;
                order->timestamp = tick.timestamp + SIGNAL_DELAY_NS; // Execute in future
                order->submission_tick_time = tick.timestamp;
                m_pending_orders.push_back(order);
            }
        }

        // Calculate PnL stats
        m_unrealized_pnl = m_position * (mid_price - (m_all_trades.empty() ? mid_price : m_all_trades.back().price)); 
        m_total_equity = m_cash + m_position * mid_price;
        m_realized_pnl = m_total_equity - 1000000.0 - m_unrealized_pnl;

        if (m_total_equity > m_peak_equity) {
            m_peak_equity = m_total_equity;
        }
        double drawdown = (m_peak_equity - m_total_equity) / m_peak_equity;
        if (drawdown > m_max_drawdown) {
            m_max_drawdown = drawdown;
        }

        auto t_end = std::chrono::high_resolution_clock::now();
        uint64_t total_lat = std::chrono::duration_cast<std::chrono::nanoseconds>(t_end - t_start).count();

        // Warm-up logic: skip logging cold-start/JIT noise
        if (i >= WARMUP_TICKS) {
            m_tick_processing_latencies.push_back(total_lat);
            m_inference_latencies.push_back(inf_lat);
        }

        // Write row to CSV
        csv << tick.timestamp << ","
            << i << ","
            << mid_price << ","
            << signal << ","
            << m_position << ","
            << m_cash << ","
            << m_realized_pnl << ","
            << m_unrealized_pnl << ","
            << m_total_equity << ","
            << total_lat << ","
            << inf_lat << "\n";
    }

    csv.close();
    Logger::instance().info("Backtest execution finished. Output logs saved to " + output_csv_path);
    return true;
}



void Engine::print_summary() const {
    if (m_tick_processing_latencies.empty()) {
        std::cout << "No backtest data to summarize." << std::endl;
        return;
    }

    // Sort latencies for percentiles
    std::vector<uint64_t> sorted_proc = m_tick_processing_latencies;
    std::vector<uint64_t> sorted_inf = m_inference_latencies;
    std::sort(sorted_proc.begin(), sorted_proc.end());
    std::sort(sorted_inf.begin(), sorted_inf.end());

    size_t n = sorted_proc.size();
    
    double mean_proc = 0.0;
    for (uint64_t l : sorted_proc) mean_proc += l;
    mean_proc /= n;

    double mean_inf = 0.0;
    for (uint64_t l : sorted_inf) mean_inf += l;
    mean_inf /= n;

    uint64_t p50_proc = sorted_proc[n / 2];
    uint64_t p90_proc = sorted_proc[static_cast<size_t>(n * 0.90)];
    uint64_t p99_proc = sorted_proc[static_cast<size_t>(n * 0.99)];
    uint64_t p999_proc = sorted_proc[static_cast<size_t>(n * 0.999)];

    uint64_t p50_inf = sorted_inf[n / 2];
    uint64_t p90_inf = sorted_inf[static_cast<size_t>(n * 0.90)];
    uint64_t p99_inf = sorted_inf[static_cast<size_t>(n * 0.99)];

    double total_return = (m_total_equity - 1000000.0) / 1000000.0 * 100.0;

    std::cout << "\n" << std::string(50, '=') << "\n";
    std::cout << "         HYBRID QUANT ENGINE BACKTEST SUMMARY\n";
    std::cout << std::string(50, '=') << "\n";
    std::cout << std::left << std::setw(25) << "Symbol:" << m_symbol << "\n";
    std::cout << std::left << std::setw(25) << "Processed Ticks:" << n << "\n";
    std::cout << std::left << std::setw(25) << "Executed Trades:" << m_all_trades.size() << "\n";
    std::cout << std::left << std::setw(25) << "Final Equity:" << "$" << std::fixed << std::setprecision(2) << m_total_equity << "\n";
    std::cout << std::left << std::setw(25) << "Total Return:" << std::fixed << std::setprecision(4) << total_return << "%\n";
    std::cout << std::left << std::setw(25) << "Max Drawdown:" << std::fixed << std::setprecision(4) << (m_max_drawdown * 100.0) << "%\n";
    
    std::cout << "\n" << std::string(50, '-') << "\n";
    std::cout << "         LATENCY BENCHMARKS (Nanoseconds)\n";
    std::cout << std::string(50, '-') << "\n";
    
    std::cout << std::left << std::setw(15) << "Metric" 
              << std::right << std::setw(15) << "Total Loop" 
              << std::right << std::setw(18) << "ML Inference" << "\n";
              
    std::cout << std::left << std::setw(15) << "Mean:" 
              << std::right << std::setw(15) << std::fixed << std::setprecision(1) << mean_proc 
              << std::right << std::setw(18) << std::fixed << std::setprecision(1) << mean_inf << "\n";
              
    std::cout << std::left << std::setw(15) << "p50 (Median):" 
              << std::right << std::setw(15) << p50_proc 
              << std::right << std::setw(18) << p50_inf << "\n";
              
    std::cout << std::left << std::setw(15) << "p90:" 
              << std::right << std::setw(15) << p90_proc 
              << std::right << std::setw(18) << p90_inf << "\n";
              
    std::cout << std::left << std::setw(15) << "p99:" 
              << std::right << std::setw(15) << p99_proc 
              << std::right << std::setw(18) << p99_inf << "\n";
              
    std::cout << std::left << std::setw(15) << "p99.9:" 
              << std::right << std::setw(15) << p999_proc 
              << std::right << std::setw(18) << "-" << "\n";
              
    std::cout << std::string(50, '=') << "\n\n";
}
