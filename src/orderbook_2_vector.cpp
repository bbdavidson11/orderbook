#include "orderbook_2_vector.hpp"

template <class T, class Compare>
void Orderbook2Vector::addOrder(T& levels, Price price, Volume volume, Compare comp) {
    auto it = std::lower_bound(levels.begin(), levels.end(), price,
        [comp](const auto& level, Price p) { return comp(level.first, p); });
    
    if (it != levels.end() && it->first == price) {
        it->second += volume;
    } else {
        levels.insert(it, {price, volume});
    }
}

template <class T, class Compare>
void Orderbook2Vector::modifyOrder(T& levels, Price price, Volume volume, Compare comp) {
    auto it = std::lower_bound(levels.begin(), levels.end(), price,
        [comp](const auto& level, Price p) { return comp(level.first, p); });
    
    if (it != levels.end() && it->first == price) {
        it->second = volume;
    }
}

template <class T, class Compare>
void Orderbook2Vector::deleteOrder(T& levels, Price price, Compare comp) {
    auto it = std::lower_bound(levels.begin(), levels.end(), price,
        [comp](const auto& level, Price p) { return comp(level.first, p); });
    
    if (it != levels.end() && it->first == price) {
        it->second -= 1;
        if (it->second <= 0) {
            levels.erase(it);
        }
    }
}

void Orderbook2Vector::addOrder(Side side, Price price, Volume volume) {
    if (side == Side::Bid) {
        addOrder(mBidLevels, price, volume, std::greater<Price>());
    } else {
        addOrder(mAskLevels, price, volume, std::less<Price>());
    }
}

void Orderbook2Vector::modifyOrder(Side side, Price price, Volume volume) {
    if (side == Side::Bid) {
        modifyOrder(mBidLevels, price, volume, std::greater<Price>());
    } else {
        modifyOrder(mAskLevels, price, volume, std::less<Price>());
    }
}

void Orderbook2Vector::deleteOrder(Side side, Price price) {
    if (side == Side::Bid) {
        deleteOrder(mBidLevels, price, std::greater<Price>());
    } else {
        deleteOrder(mAskLevels, price, std::less<Price>());
    }
}
