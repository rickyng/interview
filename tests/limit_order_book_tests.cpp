#define CATCH_CONFIG_MAIN
#include "catch.hpp"
#include "LimitOrderBook.h"
#include <vector>

static int totalQuantityAtPrice(const LimitOrderBook<>::PriceMapBuy& map, LimitOrderBook<>::Price price) {
    auto it = map.find(price);
    if (it == map.end()) return 0;
    int sum = 0;
    for (const auto& o : it->second) sum += o.quantity;
    return sum;
}
static int totalQuantityAtPrice(const LimitOrderBook<>::PriceMapSell& map, LimitOrderBook<>::Price price) {
    auto it = map.find(price);
    if (it == map.end()) return 0;
    int sum = 0;
    for (const auto& o : it->second) sum += o.quantity;
    return sum;
}

TEST_CASE("Incoming buy matches existing sell partially") {
    LimitOrderBook<> book;
    book.addSellOrder(100.0, 5);
    book.addBuyOrder(100.0, 3); // should match 3, leaving sell with qty 2
    REQUIRE(totalQuantityAtPrice(book.getSellOrders(), 100.0) == 2);
    REQUIRE(book.getBuyOrders().empty());
}

TEST_CASE("Incoming sell matches existing buy partially") {
    LimitOrderBook<> book;
    book.addBuyOrder(101.0, 10);
    book.addSellOrder(100.0, 4); // should match against buy@101, leaving buy with qty 6
    REQUIRE(totalQuantityAtPrice(book.getBuyOrders(), 101.0) == 6);
    REQUIRE(book.getSellOrders().empty());
}

TEST_CASE("Exact match removes both") {
    LimitOrderBook<> book;
    book.addBuyOrder(100.0, 5);
    book.addSellOrder(100.0, 5);
    REQUIRE(book.getBuyOrders().empty());
    REQUIRE(book.getSellOrders().empty());
}

TEST_CASE("Multiple levels matching") {
    LimitOrderBook<> book;
    book.addSellOrder(100.0, 2);
    book.addSellOrder(101.0, 3);
    // incoming buy at 101 should match sell@100 then sell@101
    book.addBuyOrder(101.0, 4);
    // After matching: sell@100 removed (2), sell@101 reduced by 2 -> 1 left
    REQUIRE(totalQuantityAtPrice(book.getSellOrders(), 100.0) == 0);
    REQUIRE(totalQuantityAtPrice(book.getSellOrders(), 101.0) == 1);
    REQUIRE(book.getBuyOrders().empty());
}

TEST_CASE("matchOrders idempotent and processes remaining matches") {
    LimitOrderBook<> book;
    book.addBuyOrder(102.0, 5);
    book.addSellOrder(101.0, 3);
    // add another buy to create matching levels
    book.addBuyOrder(103.0, 2);
    book.matchOrders();
    REQUIRE( (book.getSellOrders().empty() ||  book.getBuyOrders().empty()) );
}

TEST_CASE("Trade callback records trades") {
    LimitOrderBook<> book;
    std::vector<std::pair<double, int>> trades;
    book.setTradeCallback([&trades](double price, int qty) {
        trades.emplace_back(price, qty);
    });
    book.addSellOrder(100.0, 5);
    book.addBuyOrder(101.0, 3);
    REQUIRE(trades.size() == 1);
    REQUIRE(trades[0].first == Approx(100.0));
    REQUIRE(trades[0].second == 3);
}

TEST_CASE("Top-price precheck short-circuits when no match") {
    LimitOrderBook<> book;
    std::vector<std::pair<double, int>> trades;
    book.setTradeCallback([&trades](double price, int qty) { trades.emplace_back(price, qty); });
    // resting sell is higher than incoming buy -> no match should occur
    book.addSellOrder(105.0, 5);
    book.addBuyOrder(100.0, 3);
    REQUIRE(trades.empty());
    REQUIRE(totalQuantityAtPrice(book.getSellOrders(), 105.0) == 5);
    REQUIRE(totalQuantityAtPrice(book.getBuyOrders(), 100.0) == 3);
}

TEST_CASE("Top-price precheck allows matching when possible") {
    LimitOrderBook<> book;
    std::vector<std::pair<double, int>> trades;
    book.setTradeCallback([&trades](double price, int qty) { trades.emplace_back(price, qty); });
    // resting sell is <= incoming buy -> match occurs
    book.addSellOrder(100.0, 5);
    book.addBuyOrder(102.0, 3);
    REQUIRE(trades.size() == 1);
    REQUIRE(trades[0].first == Approx(100.0));
    REQUIRE(trades[0].second == 3);
}

TEST_CASE("Trade price policy - Midpoint (class-template)") {
    LimitOrderBook<MidpointPrice> book;
    std::vector<std::pair<double, int>> trades;
    book.setTradeCallback([&trades](double price, int qty){ trades.emplace_back(price, qty); });
    book.addSellOrder(100.0, 5);
    book.addBuyOrder(102.0, 3);
    REQUIRE(trades.size() == 1);
    REQUIRE(trades[0].first == Approx(101.0));
    REQUIRE(trades[0].second == 3);
}

TEST_CASE("Trade price policy - Aggressor (class-template)") {
    LimitOrderBook<AggressorPrice> book;
    std::vector<std::pair<double, int>> trades;
    book.setTradeCallback([&trades](double price, int qty){ trades.emplace_back(price, qty); });
    book.addSellOrder(100.0, 5);
    book.addBuyOrder(103.0, 4);
    REQUIRE(trades.size() == 1);
    REQUIRE(trades[0].first == Approx(103.0));
    REQUIRE(trades[0].second == 4);
}

TEST_CASE("Add returns ID and CancelOrder works") {
    LimitOrderBook<> book;
    uint64_t id = book.addBuyOrder(100.0, 5);
    REQUIRE(id != 0);
    // present in book
    auto it = book.getBuyOrders().find(100.0);
    REQUIRE(it != book.getBuyOrders().end());

    REQUIRE(book.cancelOrder(id));
    // no longer present
    REQUIRE(book.getBuyOrders().find(100.0) == book.getBuyOrders().end());

    // cancelling again returns false
    REQUIRE(book.cancelOrder(id) == false);
}

TEST_CASE("Cancel partially filled order preserves and then removes") {
    LimitOrderBook<> book;
    uint64_t id = book.addBuyOrder(100.0, 5);
    REQUIRE(id != 0);
    book.addSellOrder(100.0, 2); // partial fill, buy reduces to 3
    auto const& buys_after = book.getBuyOrders().at(100.0);
    REQUIRE(buys_after.front().id == id);
    REQUIRE(buys_after.front().quantity == 3);
    REQUIRE(book.cancelOrder(id));
    REQUIRE(book.getBuyOrders().find(100.0) == book.getBuyOrders().end());
}
TEST_CASE("Order IDs are assigned and preserved through partial fills") {
    LimitOrderBook<> book;
    // Add two buy orders at the same price
    book.addBuyOrder(100.0, 5); // id 1
    book.addBuyOrder(100.0, 3); // id 2

    auto const& buys = book.getBuyOrders().at(100.0);
    REQUIRE(buys.size() == 2);
    auto it = buys.begin();
    REQUIRE(it != buys.end());
    auto firstId = it->id;
    ++it;
    REQUIRE(it != buys.end());
    auto secondId = it->id;
    REQUIRE(firstId != secondId);
    REQUIRE(firstId == 1);
    REQUIRE(secondId == 2);

    // Partial sell should reduce the first (oldest) order but keep its id
    book.addSellOrder(100.0, 2);
    auto const& buys_after = book.getBuyOrders().at(100.0);
    REQUIRE(buys_after.front().id == 1);
    REQUIRE(buys_after.front().quantity == 3);
}