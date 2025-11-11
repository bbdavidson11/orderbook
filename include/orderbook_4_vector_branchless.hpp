#pragma once
#include <vector>
#include <string>
#include <cstdint>
#include <algorithm>
#include "orderbook_types.hpp"

class Orderbook4VectorBranchless {
public:
    explicit Orderbook4VectorBranchless(const std::string& sym) : symbol(sym) {}

    void addOrder(Side side, Price price, Volume volume);
    void modifyOrder(Side side, Price price, Volume volume);
    void deleteOrder(Side side, Price price);

    std::string symbol;

private:
    std::vector<std::pair<Price, Volume>> mBidLevels;
    std::vector<std::pair<Price, Volume>> mAskLevels;

    template <class ForwardIt, class T, class Compare>
    ForwardIt branchless_lower_bound(ForwardIt first, ForwardIt last, const T& value, Compare comp);

    template <class T, class Compare>
    void addOrder(T& levels, Price price, Volume volume, Compare comp);
    template <class T, class Compare>
    void modifyOrder(T& levels, Price price, Volume volume, Compare comp);
    template <class T, class Compare>
    void deleteOrder(T& levels, Price price, Compare comp);
};
