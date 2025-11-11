#include "orderbook_3_vector_reversed.hpp"

template <class T, class Compare>
void Orderbook3VectorReversed::addOrder(T& levels, Price price, Volume volume, Compare comp) {
    auto it = std::lower_bound(levels.begin(), levels.end(), price,
        [comp](const auto& level, Price p) { return comp(level.first, p); });
    
    if (it != levels.end() && it->first == price) {
        it->second += volume;
    } else {
        levels.insert(it, {price, volume});
    }
}

template <class T, class Compare>
void Orderbook3VectorReversed::modifyOrder(T& levels, Price price, Volume volume, Compare comp) {
    auto it = std::lower_bound(levels.begin(), levels.end(), price,
        [comp](const auto& level, Price p) { return comp(level.first, p); });
    
    if (it != levels.end() && it->first == price) {
        it->second = volume;
    }
}

template <class T, class Compare>
void Orderbook3VectorReversed::deleteOrder(T& levels, Price price, Compare comp) {
    auto it = std::lower_bound(levels.begin(), levels.end(), price,
        [comp](const auto& level, Price p) { return comp(level.first, p); });
    
    if (it != levels.end() && it->first == price) {
        it->second -= 1;
        if (it->second <= 0) {
            levels.erase(it);
        }
    }
}

void Orderbook3VectorReversed::addOrder(Side side, Price price, Volume volume) {
    if (side == Side::Bid) {
        addOrder(mBidLevels, price, volume, std::less<Price>());
    } else {
        addOrder(mAskLevels, price, volume, std::greater<Price>());
    }
}

void Orderbook3VectorReversed::modifyOrder(Side side, Price price, Volume volume) {
    if (side == Side::Bid) {
        modifyOrder(mBidLevels, price, volume, std::less<Price>());
    } else {
        modifyOrder(mAskLevels, price, volume, std::greater<Price>());
    }
}

void Orderbook3VectorReversed::deleteOrder(Side side, Price price) {
    if (side == Side::Bid) {
        deleteOrder(mBidLevels, price, std::less<Price>());
    } else {
        deleteOrder(mAskLevels, price, std::greater<Price>());
    }
}
