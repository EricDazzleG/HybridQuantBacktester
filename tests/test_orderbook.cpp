#include <gtest/gtest.h>
#include "core/OrderBook.h"

TEST(OrderBookTest, UpdateMarketDepth) {
    OrderBook book;
    Tick tick{};
    tick.bid_price[0] = 100.0;
    tick.bid_volume[0] = 10.0;
    tick.ask_price[0] = 101.0;
    tick.ask_volume[0] = 15.0;

    book.update_market_depth(tick);
    
    EXPECT_DOUBLE_EQ(book.get_bid_price(0), 100.0);
    EXPECT_DOUBLE_EQ(book.get_bid_volume(0), 10.0);
    EXPECT_DOUBLE_EQ(book.get_ask_price(0), 101.0);
    EXPECT_DOUBLE_EQ(book.get_ask_volume(0), 15.0);
    EXPECT_DOUBLE_EQ(book.get_mid_price(), 100.5);
}

TEST(OrderBookTest, SubmitAndCancelOrder) {
    OrderBook book;
    Tick tick{};
    tick.bid_price[0] = 100.0;
    tick.bid_volume[0] = 10.0;
    book.update_market_depth(tick);

    Order o1{};
    o1.order_id = 1;
    o1.price = 100.0;
    o1.volume = 5.0;
    o1.is_buy = true;

    book.submit_order(&o1);
    EXPECT_EQ(book.active_orders().size(), 1);
    EXPECT_DOUBLE_EQ(o1.volume_ahead, 10.0); // Bids volume is 10.0, so 10.0 volume ahead of us

    bool canceled = book.cancel_order(1);
    EXPECT_TRUE(canceled);
    EXPECT_EQ(book.active_orders().size(), 0);
    EXPECT_FALSE(o1.is_active);
}

TEST(OrderBookTest, PriceCrossMatch) {
    OrderBook book;
    Tick tick1{};
    tick1.bid_price[0] = 100.0;
    tick1.ask_price[0] = 101.0;
    book.update_market_depth(tick1);

    Order o1{};
    o1.order_id = 1;
    o1.price = 101.5; // Buy limit crosses best ask
    o1.volume = 2.0;
    o1.is_buy = true;
    o1.timestamp = 1000;
    o1.submission_tick_time = 1000;

    book.submit_order(&o1);

    Tick tick2{};
    tick2.bid_price[0] = 100.0;
    tick2.ask_price[0] = 101.0; // Price remains, matches order
    
    std::vector<Trade> trades;
    std::vector<Order*> completed;
    book.match_orders(tick2, trades, completed, 2000);

    ASSERT_EQ(trades.size(), 1);
    EXPECT_EQ(trades[0].order_id, 1);
    EXPECT_DOUBLE_EQ(trades[0].price, 101.5);
    EXPECT_DOUBLE_EQ(trades[0].volume, 2.0);
    EXPECT_EQ(trades[0].side, 'B');
    EXPECT_EQ(trades[0].execution_latency_ns, 1000); // 2000 (current) - 1000 (submission)
    
    ASSERT_EQ(completed.size(), 1);
    EXPECT_EQ(completed[0]->order_id, 1);
}

TEST(OrderBookTest, TouchPriceQueueMatch) {
    OrderBook book;
    Tick tick1{};
    tick1.bid_price[0] = 100.0;
    tick1.bid_volume[0] = 10.0; // 10 units of bid ahead
    tick1.ask_price[0] = 101.0;
    book.update_market_depth(tick1);

    Order o1{};
    o1.order_id = 1;
    o1.price = 100.0; // Placed at best bid
    o1.volume = 5.0;
    o1.is_buy = true;
    o1.timestamp = 1000;
    o1.submission_tick_time = 1000;

    book.submit_order(&o1);
    EXPECT_DOUBLE_EQ(o1.volume_ahead, 10.0);

    std::vector<Trade> trades;
    std::vector<Order*> completed;

    // Tick 2: A trade occurs at 100.0 of size 4.0
    Tick tick2{};
    tick2.bid_price[0] = 100.0;
    tick2.bid_volume[0] = 10.0;
    tick2.ask_price[0] = 101.0;
    tick2.last_trade_price = 100.0;
    tick2.last_trade_volume = 4.0;
    
    book.match_orders(tick2, trades, completed, 1500);
    EXPECT_EQ(trades.size(), 0); // No fill yet, volume ahead is 10 - 4 = 6
    EXPECT_DOUBLE_EQ(o1.volume_ahead, 6.0);

    // Tick 3: Another trade occurs at 100.0 of size 8.0 (overflows queue by 2.0)
    Tick tick3{};
    tick3.bid_price[0] = 100.0;
    tick3.bid_volume[0] = 10.0;
    tick3.ask_price[0] = 101.0;
    tick3.last_trade_price = 100.0;
    tick3.last_trade_volume = 8.0;

    book.match_orders(tick3, trades, completed, 2000);
    
    // We should get a partial fill of 2.0 units
    ASSERT_EQ(trades.size(), 1);
    EXPECT_EQ(trades[0].order_id, 1);
    EXPECT_DOUBLE_EQ(trades[0].volume, 2.0);
    EXPECT_DOUBLE_EQ(o1.volume_filled, 2.0);
    EXPECT_DOUBLE_EQ(o1.volume_ahead, 0.0);
    EXPECT_EQ(completed.size(), 0); // Order not fully filled yet

    trades.clear();

    // Tick 4: Final trade at 100.0 of size 3.0
    Tick tick4{};
    tick4.bid_price[0] = 100.0;
    tick4.bid_volume[0] = 10.0;
    tick4.ask_price[0] = 101.0;
    tick4.last_trade_price = 100.0;
    tick4.last_trade_volume = 3.0;

    book.match_orders(tick4, trades, completed, 2500);
    
    // Remaining 3.0 units should fill, completing the order
    ASSERT_EQ(trades.size(), 1);
    EXPECT_DOUBLE_EQ(trades[0].volume, 3.0);
    EXPECT_DOUBLE_EQ(o1.volume_filled, 5.0);
    
    ASSERT_EQ(completed.size(), 1);
    EXPECT_EQ(completed[0]->order_id, 1);
}

TEST(OrderBookTest, QueueDecayCancellationMatch) {
    OrderBook book;
    Tick tick1{};
    tick1.bid_price[0] = 100.0;
    tick1.bid_volume[0] = 10.0; // 10 units at start
    tick1.ask_price[0] = 101.0;
    book.update_market_depth(tick1);

    Order o1{};
    o1.order_id = 1;
    o1.price = 100.0;
    o1.volume = 5.0;
    o1.is_buy = true;
    o1.timestamp = 1000;
    o1.submission_tick_time = 1000;

    book.submit_order(&o1);
    EXPECT_DOUBLE_EQ(o1.volume_ahead, 10.0);

    std::vector<Trade> trades;
    std::vector<Order*> completed;

    // Tick 2: Level volume drops to 6.0, no trades (4.0 units canceled by others ahead of us)
    Tick tick2{};
    tick2.bid_price[0] = 100.0;
    tick2.bid_volume[0] = 6.0; // Volume decreased to 6.0
    tick2.ask_price[0] = 101.0;
    tick2.last_trade_price = 0.0;
    tick2.last_trade_volume = 0.0;

    book.match_orders(tick2, trades, completed, 1500);
    EXPECT_EQ(trades.size(), 0);
    EXPECT_DOUBLE_EQ(o1.volume_ahead, 6.0); // Decayed from 10.0 to 6.0

    // Tick 3: A trade of 8.0 occurs at 100.0 (overflows our 6.0 volume ahead by 2.0)
    Tick tick3{};
    tick3.bid_price[0] = 100.0;
    tick3.bid_volume[0] = 6.0;
    tick3.ask_price[0] = 101.0;
    tick3.last_trade_price = 100.0;
    tick3.last_trade_volume = 8.0;

    book.match_orders(tick3, trades, completed, 2000);
    
    // We should be filled by 2.0 units
    ASSERT_EQ(trades.size(), 1);
    EXPECT_DOUBLE_EQ(trades[0].volume, 2.0);
    EXPECT_DOUBLE_EQ(o1.volume_filled, 2.0);
    EXPECT_DOUBLE_EQ(o1.volume_ahead, 0.0);
}
