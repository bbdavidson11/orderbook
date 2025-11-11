#include "coinbase_to_orderbook.hpp"
#include <nlohmann/json.hpp>

std::vector<CoinbaseToOrderbook::OrderbookOp> 
CoinbaseToOrderbook::processMessage(const std::string& json_message) {
    std::vector<OrderbookOp> result;
    auto json = nlohmann::json::parse(json_message, nullptr, false);
    if (json.is_discarded() || !json.contains("events")) return result;
    for (const auto& event : json["events"]) {
        if (!event.contains("updates")) continue;
        bool is_snapshot = event.value("type", "") == "snapshot";
        for (const auto& update : event["updates"]) {
            std::string side = update.value("side", "");
            std::string price_str = update.value("price_level", "");
            std::string quantity_str = update.value("new_quantity", "");
            if (price_str.empty() || quantity_str.empty()) continue;
            
            OrderbookOp op;
            if (side == "bid") op.side = Side::Bid;
            else if (side == "ask") op.side = Side::Ask;
            else continue;
            
            // Convert price to integer ticks (4 decimal places for crypto)
            op.price = static_cast<Price>(std::stod(price_str) * 10000.0 + 0.5);
            op.volume = static_cast<Volume>(std::stod(quantity_str));
            // Zero quantity means delete, snapshot entries are adds, otherwise modify
            op.type = (op.volume == 0) ? OrderbookOp::Delete : is_snapshot ? OrderbookOp::Add : OrderbookOp::Modify;
            result.push_back(op);
        }
    }
    return result;
}
