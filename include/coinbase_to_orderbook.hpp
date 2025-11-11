#pragma once
#include "orderbook_types.hpp"
#include <string>
#include <vector>

class CoinbaseToOrderbook {
public:
    struct OrderbookOp {
        enum Type { Add, Modify, Delete };
        Type type;
        Side side;
        Price price;
        Volume volume;
    };
    
    static std::vector<OrderbookOp> processMessage(const std::string& json_message);
};

