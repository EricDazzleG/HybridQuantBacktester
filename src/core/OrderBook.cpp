#include "core/OrderBook.h"
#include <algorithm>
#include <iostream>

OrderBook::OrderBook() = default;

void OrderBook::update_market_depth(const Tick& tick) {
    for (size_t i = 0; i < 5; ++i) {
        m_bid_prices[i] = tick.bid_price[i];
        m_bid_volumes[i] = tick.bid_volume[i];
        m_ask_prices[i] = tick.ask_price[i];
        m_ask_volumes[i] = tick.ask_volume[i];
    }
}

void OrderBook::submit_order(Order* order) {
    order->volume_filled = 0.0;
    order->is_active = true;
    
    // Calculate initial volume ahead in the queue
    double vol_ahead = 0.0;
    if (order->is_buy) {
        // If order price matches a current bid level, queue behind existing volume
        for (size_t i = 0; i < 5; ++i) {
            if (std::abs(order->price - m_bid_prices[i]) < 1e-5) {
                vol_ahead = m_bid_volumes[i];
                break;
            }
        }
    } else {
        // If order price matches a current ask level, queue behind existing volume
        for (size_t i = 0; i < 5; ++i) {
            if (std::abs(order->price - m_ask_prices[i]) < 1e-5) {
                vol_ahead = m_ask_volumes[i];
                break;
            }
        }
    }
    
    order->volume_ahead = vol_ahead;
    order->last_seen_level_volume = vol_ahead;
    m_active_orders.push_back(order);
}

bool OrderBook::cancel_order(uint64_t order_id) {
    auto it = std::find_if(m_active_orders.begin(), m_active_orders.end(),
        [order_id](const Order* o) { return o->order_id == order_id; });
        
    if (it != m_active_orders.end()) {
        (*it)->is_active = false;
        m_active_orders.erase(it);
        return true;
    }
    return false;
}

void OrderBook::match_orders(const Tick& tick, std::vector<Trade>& out_trades, std::vector<Order*>& out_completed_orders, uint64_t current_time) {
    update_market_depth(tick);
    
    for (auto* order : m_active_orders) {
        if (!order->is_active) continue;
        
        // Simulate queue cancellations (decay volume_ahead if level volumes decrease without trades)
        if (order->is_buy) {
            for (size_t k = 0; k < 5; ++k) {
                if (std::abs(order->price - m_bid_prices[k]) < 1e-5) {
                    double current_level_vol = m_bid_volumes[k];
                    double level_vol_change = order->last_seen_level_volume - current_level_vol;
                    double trade_reduction = (std::abs(tick.last_trade_price - order->price) < 1e-5) ? tick.last_trade_volume : 0.0;
                    double cancel_reduction = level_vol_change - trade_reduction;
                    if (cancel_reduction > 0.0) {
                        order->volume_ahead = std::max(0.0, order->volume_ahead - cancel_reduction);
                    }
                    order->last_seen_level_volume = current_level_vol;
                    break;
                }
            }
        } else {
            for (size_t k = 0; k < 5; ++k) {
                if (std::abs(order->price - m_ask_prices[k]) < 1e-5) {
                    double current_level_vol = m_ask_volumes[k];
                    double level_vol_change = order->last_seen_level_volume - current_level_vol;
                    double trade_reduction = (std::abs(tick.last_trade_price - order->price) < 1e-5) ? tick.last_trade_volume : 0.0;
                    double cancel_reduction = level_vol_change - trade_reduction;
                    if (cancel_reduction > 0.0) {
                        order->volume_ahead = std::max(0.0, order->volume_ahead - cancel_reduction);
                    }
                    order->last_seen_level_volume = current_level_vol;
                    break;
                }
            }
        }
        
        bool is_filled = false;
        double fill_vol = 0.0;
        
        if (order->is_buy) {
            // Case 1: Best ask crosses below/at our buy limit price -> Immediate full fill
            if (m_ask_prices[0] <= order->price + 1e-5) {
                fill_vol = order->volume - order->volume_filled;
                is_filled = true;
            }
            // Case 2: Market trade happened below our buy price -> Filled because we had priority
            else if (tick.last_trade_price > 0.0 && tick.last_trade_price < order->price - 1e-5) {
                fill_vol = order->volume - order->volume_filled;
                is_filled = true;
            }
            // Case 3: Market trade happened exactly at our buy price -> Reduce volume ahead, fill overflow
            else if (tick.last_trade_price > 0.0 && std::abs(tick.last_trade_price - order->price) < 1e-5) {
                double trade_vol = tick.last_trade_volume;
                if (order->volume_ahead > 0.0) {
                    double consumed = std::min(order->volume_ahead, trade_vol);
                    order->volume_ahead -= consumed;
                    trade_vol -= consumed;
                }
                
                if (order->volume_ahead <= 0.0 && trade_vol > 0.0) {
                    double remaining = order->volume - order->volume_filled;
                    fill_vol = std::min(trade_vol, remaining);
                    order->volume_filled += fill_vol;
                    if (order->volume_filled >= order->volume - 1e-5) {
                        is_filled = true;
                    }
                }
            }
        } else {
            // Case 1: Best bid crosses above/at our sell limit price -> Immediate full fill
            if (m_bid_prices[0] >= order->price - 1e-5) {
                fill_vol = order->volume - order->volume_filled;
                is_filled = true;
            }
            // Case 2: Market trade happened above our sell price -> Filled
            else if (tick.last_trade_price > 0.0 && tick.last_trade_price > order->price + 1e-5) {
                fill_vol = order->volume - order->volume_filled;
                is_filled = true;
            }
            // Case 3: Market trade happened exactly at our sell price
            else if (tick.last_trade_price > 0.0 && std::abs(tick.last_trade_price - order->price) < 1e-5) {
                double trade_vol = tick.last_trade_volume;
                if (order->volume_ahead > 0.0) {
                    double consumed = std::min(order->volume_ahead, trade_vol);
                    order->volume_ahead -= consumed;
                    trade_vol -= consumed;
                }
                
                if (order->volume_ahead <= 0.0 && trade_vol > 0.0) {
                    double remaining = order->volume - order->volume_filled;
                    fill_vol = std::min(trade_vol, remaining);
                    order->volume_filled += fill_vol;
                    if (order->volume_filled >= order->volume - 1e-5) {
                        is_filled = true;
                    }
                }
            }
        }
        
        if (fill_vol > 0.0) {
            Trade t;
            t.order_id = order->order_id;
            t.price = order->price;
            t.volume = fill_vol;
            t.side = order->is_buy ? 'B' : 'S';
            t.timestamp = current_time;
            t.execution_latency_ns = current_time - order->submission_tick_time;
            out_trades.push_back(t);
        }
        
        if (is_filled) {
            order->volume_filled = order->volume;
            order->is_active = false;
            out_completed_orders.push_back(order);
        }
    }
    
    // Erase inactive orders
    m_active_orders.erase(
        std::remove_if(m_active_orders.begin(), m_active_orders.end(),
            [](const Order* o) { return !o->is_active; }),
        m_active_orders.end()
    );
}
