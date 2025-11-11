#include "orderbook_6_vector_linear.hpp"

template <class T, class Compare>
void Orderbook6VectorLinear::addOrder(T& levels, Price price, Volume volume, Compare comp) {
    if (levels.empty()) {
        levels.push_back({price, volume});
        return;
    }
    
    for (auto it = levels.rbegin(); it != levels.rend(); ++it) {
        if (it->first == price) {
            it->second += volume;
            return;
        }
        if (comp(it->first, price)) {
            levels.insert(it.base(), {price, volume});
            return;
        }
    }
    
    levels.insert(levels.begin(), {price, volume});
}

template <class T, class Compare>
void Orderbook6VectorLinear::modifyOrder(T& levels, Price price, Volume volume, Compare comp) {
    for (auto it = levels.rbegin(); it != levels.rend(); ++it) {
        if (it->first == price) {
            it->second = volume;
            return;
        }
    }
}

template <class T, class Compare>
void Orderbook6VectorLinear::deleteOrder(T& levels, Price price, Compare comp) {
    for (auto it = levels.rbegin(); it != levels.rend(); ++it) {
        if (it->first == price) {
            it->second -= 1;
            if (it->second <= 0) {
                levels.erase(std::next(it).base());
            }
            return;
        }
    }
}

void Orderbook6VectorLinear::addOrder(Side side, Price price, Volume volume) {
    if (side == Side::Bid) {
        addOrder(mBidLevels, price, volume, std::less<Price>());
    } else {
        addOrder(mAskLevels, price, volume, std::greater<Price>());
    }
}

void Orderbook6VectorLinear::modifyOrder(Side side, Price price, Volume volume) {
    if (side == Side::Bid) {
        modifyOrder(mBidLevels, price, volume, std::less<Price>());
    } else {
        modifyOrder(mAskLevels, price, volume, std::greater<Price>());
    }
}

void Orderbook6VectorLinear::deleteOrder(Side side, Price price) {
    if (side == Side::Bid) {
        deleteOrder(mBidLevels, price, std::less<Price>());
    } else {
        deleteOrder(mAskLevels, price, std::greater<Price>());
    }
}
