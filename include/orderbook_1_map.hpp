#pragma once
#include <map>
#include <string>
#include <cstdint>
#include "orderbook_types.hpp"

class Orderbook1Map {
public:
    explicit Orderbook1Map(const std::string& sym) : symbol(sym) {}

    void addOrder(Side side, Price price, Volume volume);
    void modifyOrder(Side side, Price price, Volume volume);
    void deleteOrder(Side side, Price price);

    std::string symbol;

private:
    std::map<Price, Volume, std::greater<Price>> mBidLevels;
    std::map<Price, Volume, std::less<Price>> mAskLevels;
};
