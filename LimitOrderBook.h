#pragma once

#include <map>
#include <list>
#include <algorithm>
#include <functional>
#include <cstdint>
#include <unordered_map>


// Simple limit order book supporting immediate matching of incoming orders.
// - Incoming orders are matched against the opposite side before being added.
// - Use `setTradeCallback` to observe executed trades (price, quantity).

// Compile-time trade price policies (default: RestingPrice)
struct RestingPrice { double operator()(double resting, double incoming) const { return resting; } };
struct AggressorPrice { double operator()(double resting, double incoming) const { return incoming; } };
struct MidpointPrice { double operator()(double resting, double incoming) const { return (resting + incoming) / 2.0; } };

template <typename PricePolicy = RestingPrice>
class LimitOrderBook {
public:
    using Price = double;
    using Quantity = int;
    using OrderID = uint64_t;
    struct Order {
        Price price;
        Quantity quantity;
        OrderID id;
        Order(Price p_, Quantity q_, OrderID id_) : price(p_), quantity(q_), id(id_) {}
    }; 
    using PriceLevel = std::list<Order>;
    using PriceMapBuy = std::map<Price, PriceLevel, std::greater<Price>>; // For buy orders (highest price first)
    using PriceMapSell = std::map<Price, PriceLevel, std::less<Price>>; // For sell orders (lowest price first)

    using TradeCallback = std::function<void(Price price_, Quantity quantity_)>;


    void setTradeCallback(TradeCallback cb_) {
        _tradeCallback = std::move(cb_);
    }

    OrderID addBuyOrder(Price price_, Quantity quantity_) {
        // Fast pre-check: if there are sell levels and top sell price <= incoming price, match
        if (!_sellOrders.empty() && _sellOrders.begin()->first <= price_) {
            matchAgainstOpposite(_sellOrders, price_, quantity_);
        }
        if (quantity_ > 0) {
            OrderID id = _nextOrderId++;
            auto& level = _buyOrders[price_];
            auto it = level.insert(level.end(), Order(price_, quantity_, id));
            _orderIndex[id] = IndexEntry{true, price_, it};
            return id;
        }
        return 0;
    }

    OrderID addSellOrder(Price price_, Quantity quantity_) {
        // Fast pre-check: if there are buy levels and top buy price >= incoming price, match
        if (!_buyOrders.empty() && _buyOrders.begin()->first >= price_) {
            matchAgainstOpposite(_buyOrders, price_, quantity_);
        }
        if (quantity_ > 0) {
            OrderID id = _nextOrderId++;
            auto& level = _sellOrders[price_];
            auto it = level.insert(level.end(), Order(price_, quantity_, id));
            _orderIndex[id] = IndexEntry{false, price_, it};
            return id;
        }
        return 0;
    }
    void matchOrders() {
        while (!_buyOrders.empty() && !_sellOrders.empty()) {
            auto& [bestBuyPrice, bestBuyLevel] = *_buyOrders.begin();
            auto& [bestSellPrice, bestSellLevel] = *_sellOrders.begin();

            if (bestBuyPrice >= bestSellPrice) {
                Order& buyOrder = bestBuyLevel.front();
                Order& sellOrder = bestSellLevel.front();
                OrderID buyId = buyOrder.id;
                OrderID sellId = sellOrder.id;

                int tradeQuantity = std::min(buyOrder.quantity, sellOrder.quantity);
                buyOrder.quantity -= tradeQuantity;
                sellOrder.quantity -= tradeQuantity;

                if (_tradeCallback) _tradeCallback(bestSellPrice, tradeQuantity);

                if (buyOrder.quantity == 0) {
                    bestBuyLevel.pop_front();
                    _orderIndex.erase(buyId);
                    if (bestBuyLevel.empty()) {
                        _buyOrders.erase(_buyOrders.begin());
                    }
                }
                if (sellOrder.quantity == 0) {
                    bestSellLevel.pop_front();
                    _orderIndex.erase(sellId);
                    if (bestSellLevel.empty()) {
                        _sellOrders.erase(_sellOrders.begin());
                    }
                }
            } else {
                break; // No more matches possible
            }
        }
    }    
    const PriceMapBuy& getBuyOrders() const {
        return _buyOrders;
    }
    const PriceMapSell& getSellOrders() const {
        return _sellOrders;
    }

    // Cancel an order by id. Returns true if the order was found and removed.
    bool cancelOrder(OrderID id_) {
        auto it = _orderIndex.find(id_);
        if (it == _orderIndex.end()) return false;
        const IndexEntry idx = it->second;
        Price price = idx._price;
        if (idx._isBuy) {
            auto mapIt = _buyOrders.find(price);
            if (mapIt != _buyOrders.end()) {
                auto& level = mapIt->second;
                level.erase(idx._it);
                if (level.empty()) _buyOrders.erase(mapIt);
                _orderIndex.erase(it);
                return true;
            }
        } else {
            auto mapIt = _sellOrders.find(price);
            if (mapIt != _sellOrders.end()) {
                auto& level = mapIt->second;
                level.erase(idx._it);
                if (level.empty()) _sellOrders.erase(mapIt);
                _orderIndex.erase(it);
                return true;
            }
        }
        // Clean up index if we couldn't find the order
        _orderIndex.erase(it);
        return false;
    }
private:
    template <typename OppositeMap>
    void processRestingLevel(OppositeMap& opposite_, typename OppositeMap::iterator it_, Price incomingPrice_, Quantity& quantity_) {
        auto& level = it_->second;
        Order& resting = level.front();
        int tradeQuantity = std::min(quantity_, resting.quantity);
        quantity_ -= tradeQuantity;
        resting.quantity -= tradeQuantity;

        Price tradePrice = PricePolicy{}(it_->first, incomingPrice_);
        if (_tradeCallback) _tradeCallback(tradePrice, tradeQuantity);

        if (resting.quantity == 0) {
            OrderID rid = resting.id;
            level.pop_front();
            if (level.empty()) {
                opposite_.erase(it_);
            }
            _orderIndex.erase(rid);
        }
    }

    template <typename OppositeMap>
    void matchAgainstOpposite(OppositeMap& opposite_, Price incomingPrice_, Quantity& quantity_) {
        auto cmp = opposite_.key_comp();
        while (quantity_ > 0 && !opposite_.empty()) {
            auto it = opposite_.begin();
            Price oppPrice = it->first;
            // if incomingPrice < oppPrice under the opposite map comparator, no match
            if (cmp(incomingPrice_, oppPrice)) break;

            processRestingLevel(opposite_, it, incomingPrice_, quantity_);
        }
    }


    PriceMapBuy _buyOrders;
    PriceMapSell _sellOrders;
    TradeCallback _tradeCallback;
    struct IndexEntry { bool _isBuy; Price _price; typename PriceLevel::iterator _it; };
    std::unordered_map<OrderID, IndexEntry> _orderIndex; // id -> (isBuy, price, iterator)
    OrderID _nextOrderId = 1;
};