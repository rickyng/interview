#pragma once

#include <map>
#include <deque>
#include <algorithm>
#include <functional>


// Simple limit order book supporting immediate matching of incoming orders.
// - Incoming orders are matched against the opposite side before being added.
// - Use `setTradeCallback` to observe executed trades (price, quantity).
class LimitOrderBook {
public:
    using Price = double;
    using Quantity = int;
    struct Order {
        Price price;
        Quantity quantity;
        Order(Price p, Quantity q) : price(p), quantity(q) {}
    }; 
    using PriceLevel = std::deque<Order>;
    using PriceMapBuy = std::map<Price, PriceLevel, std::greater<Price>>; // For buy orders (highest price first)
    using PriceMapSell = std::map<Price, PriceLevel, std::less<Price>>; // For sell orders (lowest price first)

    using TradeCallback = std::function<void(Price price, Quantity quantity)>;

    void setTradeCallback(TradeCallback cb) {
        tradeCallback = std::move(cb);
    }

    void addBuyOrder(Price price, Quantity quantity) {
        matchBuyAgainstSells(price, quantity);
        if (quantity > 0) {
            buyOrders[price].emplace_back(price, quantity);
        }
    }

    void addSellOrder(Price price, Quantity quantity) {
        matchSellAgainstBuys(price, quantity);
        if (quantity > 0) {
            sellOrders[price].emplace_back(price, quantity);
        }
    }
    void matchOrders() {
        while (!buyOrders.empty() && !sellOrders.empty()) {
            auto& bestBuyLevel = buyOrders.begin()->second;
            auto& bestSellLevel = sellOrders.begin()->second;
            Price bestBuyPrice = buyOrders.begin()->first;
            Price bestSellPrice = sellOrders.begin()->first;

            if (bestBuyPrice >= bestSellPrice) {
                Order& buyOrder = bestBuyLevel.front();
                Order& sellOrder = bestSellLevel.front();

                int tradeQuantity = std::min(buyOrder.quantity, sellOrder.quantity);
                buyOrder.quantity -= tradeQuantity;
                sellOrder.quantity -= tradeQuantity;

                // Report trade at the resting order's price (sell price)
                if (tradeCallback) tradeCallback(bestSellPrice, tradeQuantity);

                if (buyOrder.quantity == 0) {
                    bestBuyLevel.pop_front();
                    if (bestBuyLevel.empty()) {
                        buyOrders.erase(buyOrders.begin());
                    }
                }
                if (sellOrder.quantity == 0) {
                    bestSellLevel.pop_front();
                    if (bestSellLevel.empty()) {
                        sellOrders.erase(sellOrders.begin());
                    }
                }
            } else {
                break; // No more matches possible
            }
        }
    }
    const PriceMapBuy& getBuyOrders() const {
        return buyOrders;
    }
    const PriceMapSell& getSellOrders() const {
        return sellOrders;
    }
private:
    void matchBuyAgainstSells(Price price, Quantity& quantity) {
        while (quantity > 0 && !sellOrders.empty()) {
            auto bestSellIt = sellOrders.begin();
            Price bestSellPrice = bestSellIt->first;
            if (bestSellPrice > price) break;
            auto& bestSellLevel = bestSellIt->second;
            Order& sellOrder = bestSellLevel.front();
            int tradeQuantity = std::min(quantity, sellOrder.quantity);
            quantity -= tradeQuantity;
            sellOrder.quantity -= tradeQuantity;
            if (tradeCallback) tradeCallback(bestSellPrice, tradeQuantity);
            if (sellOrder.quantity == 0) {
                bestSellLevel.pop_front();
                if (bestSellLevel.empty()) {
                    sellOrders.erase(bestSellIt);
                }
            }
        }
    }

    void matchSellAgainstBuys(Price price, Quantity& quantity) {
        while (quantity > 0 && !buyOrders.empty()) {
            auto bestBuyIt = buyOrders.begin();
            Price bestBuyPrice = bestBuyIt->first;
            if (bestBuyPrice < price) break;
            auto& bestBuyLevel = bestBuyIt->second;
            Order& buyOrder = bestBuyLevel.front();
            int tradeQuantity = std::min(quantity, buyOrder.quantity);
            quantity -= tradeQuantity;
            buyOrder.quantity -= tradeQuantity;
            if (tradeCallback) tradeCallback(bestBuyPrice, tradeQuantity);
            if (buyOrder.quantity == 0) {
                bestBuyLevel.pop_front();
                if (bestBuyLevel.empty()) {
                    buyOrders.erase(bestBuyIt);
                }
            }
        }
    }

    PriceMapBuy buyOrders;
    PriceMapSell sellOrders;
    TradeCallback tradeCallback;
};