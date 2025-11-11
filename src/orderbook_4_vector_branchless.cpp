#include "orderbook_4_vector_branchless.hpp"

template <class ForwardIt, class T, class Compare>
ForwardIt Orderbook4VectorBranchless::branchless_lower_bound(ForwardIt first, ForwardIt last, const T& value, Compare comp) {
    auto length = last - first;
    while (length > 0) {
        auto half = length / 2;
        first += comp(first[half], value) * (length - half);
        length = half;
    }
    return first;
}

template <class T, class Compare>
void Orderbook4VectorBranchless::addOrder(T& levels, Price price, Volume volume, Compare comp) {
    auto it = branchless_lower_bound(levels.begin(), levels.end(), price,
        [comp](const auto& level, Price p) { return comp(level.first, p); });
    
    if (it != levels.end() && it->first == price) {
        it->second += volume;
    } else {
        levels.insert(it, {price, volume});
    }
}

template <class T, class Compare>
void Orderbook4VectorBranchless::modifyOrder(T& levels, Price price, Volume volume, Compare comp) {
    auto it = branchless_lower_bound(levels.begin(), levels.end(), price,
        [comp](const auto& level, Price p) { return comp(level.first, p); });
    
    if (it != levels.end() && it->first == price) {
        it->second = volume;
    }
}

template <class T, class Compare>
void Orderbook4VectorBranchless::deleteOrder(T& levels, Price price, Compare comp) {
    auto it = branchless_lower_bound(levels.begin(), levels.end(), price,
        [comp](const auto& level, Price p) { return comp(level.first, p); });
    
    if (it != levels.end() && it->first == price) {
        it->second -= 1;
        if (it->second <= 0) {
            levels.erase(it);
        }
    }
}

void Orderbook4VectorBranchless::addOrder(Side side, Price price, Volume volume) {
    if (side == Side::Bid) {
        addOrder(mBidLevels, price, volume, std::less<Price>());
    } else {
        addOrder(mAskLevels, price, volume, std::greater<Price>());
    }
}

void Orderbook4VectorBranchless::modifyOrder(Side side, Price price, Volume volume) {
    if (side == Side::Bid) {
        modifyOrder(mBidLevels, price, volume, std::less<Price>());
    } else {
        modifyOrder(mAskLevels, price, volume, std::greater<Price>());
    }
}

void Orderbook4VectorBranchless::deleteOrder(Side side, Price price) {
    if (side == Side::Bid) {
        deleteOrder(mBidLevels, price, std::less<Price>());
    } else {
        deleteOrder(mAskLevels, price, std::greater<Price>());
    }
}
