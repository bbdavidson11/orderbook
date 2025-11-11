#include "orderbook_1_map.hpp"

void Orderbook1Map::addOrder(Side side, Price price, Volume volume) {
    if (side == Side::Bid) {
        auto [it, inserted] = mBidLevels.try_emplace(price, volume);
        if (!inserted) {
            it->second += volume;
        }
    } else {
        auto [it, inserted] = mAskLevels.try_emplace(price, volume);
        if (!inserted) {
            it->second += volume;
        }
    }
}

void Orderbook1Map::modifyOrder(Side side, Price price, Volume volume) {
    if (side == Side::Bid) {
        mBidLevels[price] = volume;
    } else {
        mAskLevels[price] = volume;
    }
}

void Orderbook1Map::deleteOrder(Side side, Price price) {
    if (side == Side::Bid) {
        auto it = mBidLevels.find(price);
        if (it != mBidLevels.end()) {
            it->second -= 1;
            if (it->second <= 0) {
                mBidLevels.erase(it);
            }
        }
    } else {
        auto it = mAskLevels.find(price);
        if (it != mAskLevels.end()) {
            it->second -= 1;
            if (it->second <= 0) {
                mAskLevels.erase(it);
            }
        }
    }
}
