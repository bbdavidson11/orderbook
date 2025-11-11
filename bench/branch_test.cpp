#include <iostream>
#include <vector>
#include <sched.h>
#include <fstream>
#include <thread>
#include <nlohmann/json.hpp>
#include "coinbase_ws_client.hpp"
#include "coinbase_to_orderbook.hpp"
#include "ring_buffer.hpp"
#include "orderbook_2_vector.hpp"
#include "orderbook_4_vector_branchless.hpp"

void pin_to_core(int core) {
    cpu_set_t set;
    CPU_ZERO(&set);
    CPU_SET(core, &set);
    sched_setaffinity(0, sizeof(set), &set);
}

enum class Op { Add, Modify, Delete };

struct Event {
    Op op;
    Side side;
    Price price;
    Volume volume;
};

std::vector<Event> convertToEvents(const std::vector<CoinbaseToOrderbook::OrderbookOp>& ops) {
    std::vector<Event> events;
    for (const auto& op : ops) {
        Event e{.side = op.side, .price = op.price, .volume = op.volume};
        if (op.type == CoinbaseToOrderbook::OrderbookOp::Delete) e.op = Op::Delete;
        else if (op.type == CoinbaseToOrderbook::OrderbookOp::Modify) e.op = Op::Modify;
        else e.op = Op::Add;
        events.push_back(e);
    }
    return events;
}

template<typename Book>
void run_orderbook(const std::vector<Event>& warmup, const std::vector<Event>& test, const char* name) {
    Book book("BTC-USD");
    
    std::cout << "Warmup: building orderbook with " << warmup.size() << " events...\n";
    for (const auto& e : warmup) {
        if (e.op == Op::Add) book.addOrder(e.side, e.price, e.volume);
        else if (e.op == Op::Modify) book.modifyOrder(e.side, e.price, e.volume);
        else book.deleteOrder(e.side, e.price);
    }
    
    std::cout << "Testing: pure modify operations (binary search only) on " << test.size() << " events...\n";
    volatile size_t ops = 0;
    for (const auto& e : test) {
        // modifyOrder isolates binary search (no vector insert/erase overhead)
        book.modifyOrder(e.side, e.price, e.volume);
        ops++;
    }
    
    std::cout << name << ": " << ops << " search operations\n";
}

int main(int argc, char** argv) {
    pin_to_core(4);
    
    if (argc < 2) {
        std::cerr << "Usage: " << argv[0] << " <standard|branchless>\n";
        return 1;
    }
    
    std::string mode = argv[1];
    
    std::string api_key, api_secret;
    std::ifstream cred_file("credentials.json");
    if (cred_file.is_open()) {
        nlohmann::json creds;
        cred_file >> creds;
        if (creds.contains("api_key")) api_key = creds["api_key"].get<std::string>();
        if (creds.contains("api_secret")) api_secret = creds["api_secret"].get<std::string>();
    }
    
    CoinbaseWSClient client;
    
    std::cout << "Connecting to Coinbase...\n";
    if (!client.connect("BTC-USD", api_key, api_secret)) {
        std::cerr << "Failed to connect\n";
        return 1;
    }
    
    std::cout << "Collecting market data: 20K warmup + 50K test...\n";
    
    RingBuffer<Event> event_queue;
    std::vector<Event> warmup_events, test_events;
    bool collecting_warmup = true;
    bool done = false;
    
    client.setMessageCallback([&](const std::string& json_msg) {
        if (done) return;
        auto ops = CoinbaseToOrderbook::processMessage(json_msg);
        auto evts = convertToEvents(ops);
        for (const auto& e : evts) event_queue.push(e);
    });
    
    while (warmup_events.size() < 20000 || test_events.size() < 50000) {
        if (!client.isConnected() && !client.reconnect()) break;
        client.process(100);
        
        Event e;
        while (event_queue.pop(e)) {
            if (collecting_warmup) {
                if (warmup_events.size() < 20000) {
                    warmup_events.push_back(e);
                } else {
                    collecting_warmup = false;
                }
            }
            
            if (!collecting_warmup) {
                if (test_events.size() < 50000) {
                    test_events.push_back(e);
                } else {
                    done = true;
                    break;
                }
            }
        }
    }
    
    client.disconnect();
    std::cout << "Collected " << warmup_events.size() << " warmup, " << test_events.size() << " test events\n\n";
    
    if (mode == "standard") {
        run_orderbook<Orderbook2Vector>(warmup_events, test_events, "Standard Binary Search");
    } else if (mode == "branchless") {
        run_orderbook<Orderbook4VectorBranchless>(warmup_events, test_events, "Branchless Binary Search");
    }
    
    return 0;
}

