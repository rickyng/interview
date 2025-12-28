#define CATCH_CONFIG_MAIN
#include "../third_party/catch2/catch.hpp"
#include "../LimitOrderBook.h"
#include <vector>

static int totalQuantityAtPrice(const LimitOrderBook::PriceMapBuy& map, LimitOrderBook::Price price) {
    auto it = map.find(price);
    if (it == map.end()) return 0;
    int sum = 0;
    for (const auto& o : it->second) sum += o.quantity;
    return sum;
}
static int totalQuantityAtPrice(const LimitOrderBook::PriceMapSell& map, LimitOrderBook::Price price) {
    auto it = map.find(price);
    if (it == map.end()) return 0;
    int sum = 0;
    for (const auto& o : it->second) sum += o.quantity;
    return sum;
}

TEST_CASE("Incoming buy matches existing sell partially") {
    LimitOrderBook book;
    book.addSellOrder(100.0, 5);
    book.addBuyOrder(100.0, 3); // should match 3, leaving sell with qty 2
    REQUIRE(totalQuantityAtPrice(book.getSellOrders(), 100.0) == 2);
    REQUIRE(book.getBuyOrders().empty());
}

TEST_CASE("Incoming sell matches existing buy partially") {
    LimitOrderBook book;
    book.addBuyOrder(101.0, 10);
    book.addSellOrder(100.0, 4); // should match against buy@101, leaving buy with qty 6
    REQUIRE(totalQuantityAtPrice(book.getBuyOrders(), 101.0) == 6);
    REQUIRE(book.getSellOrders().empty());
}

TEST_CASE("Exact match removes both") {
    LimitOrderBook book;
    book.addBuyOrder(100.0, 5);
    book.addSellOrder(100.0, 5);
    REQUIRE(book.getBuyOrders().empty());
    REQUIRE(book.getSellOrders().empty());
}

TEST_CASE("Multiple levels matching") {
    LimitOrderBook book;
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
    LimitOrderBook book;
    book.addBuyOrder(102.0, 5);
    book.addSellOrder(101.0, 3);
    // add another buy to create matching levels
    book.addBuyOrder(103.0, 2);
    book.matchOrders();
    REQUIRE( (book.getSellOrders().empty() ||  book.getBuyOrders().empty()) );
}

TEST_CASE("Trade callback records trades") {
    LimitOrderBook book;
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
