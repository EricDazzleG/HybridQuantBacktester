#pragma once
#include <vector>
#include <string>
#include "core/Types.h"

class OrderBook {
public:
    OrderBook();
    ~OrderBook() = default;

    // Disallow copying
    OrderBook(const OrderBook&) = delete;
    OrderBook& operator=(const OrderBook&) = delete;

    // Updates internal representation of the market L2 depth
    void update_market_depth(const Tick& tick);

    // Submits an order to the book and calculates initial queue position (volume ahead)
    void submit_order(Order* order);

    // Cancels an order in the book
    bool cancel_order(uint64_t order_id);

    // Matches active orders against a new market tick
    // Returns matched trades in `out_trades` and completed orders in `out_completed_orders`
    void match_orders(const Tick& tick, std::vector<Trade>& out_trades, std::vector<Order*>& out_completed_orders, uint64_t current_time);

    // Retrieve active orders
    [[nodiscard]] const std::vector<Order*>& active_orders() const noexcept {
        return m_active_orders;
    }

    // Helper features for ML
    [[nodiscard]] double get_bid_price(size_t level) const noexcept { return m_bid_prices[level]; }
    [[nodiscard]] double get_bid_volume(size_t level) const noexcept { return m_bid_volumes[level]; }
    [[nodiscard]] double get_ask_price(size_t level) const noexcept { return m_ask_prices[level]; }
    [[nodiscard]] double get_ask_volume(size_t level) const noexcept { return m_ask_volumes[level]; }
    [[nodiscard]] double get_mid_price() const noexcept { 
        return (m_ask_prices[0] + m_bid_prices[0]) / 2.0; 
    }

private:
    double m_bid_prices[5] = {0.0};
    double m_bid_volumes[5] = {0.0};
    double m_ask_prices[5] = {0.0};
    double m_ask_volumes[5] = {0.0};

    std::vector<Order*> m_active_orders;
};
