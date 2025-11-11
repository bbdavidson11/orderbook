#include <iostream>
#include <vector>
#include <string>
#include <chrono>
#include <thread>
#include <sched.h>
#include <memory>
#include <unordered_map>
#include <algorithm>
#include <cctype>
#include <random>
#include <cxxopts.hpp>
#include <hdr_histogram.h>
#include "coinbase_ws_client.hpp"
#include "coinbase_to_orderbook.hpp"
#include <fstream>
#include <nlohmann/json.hpp>
#include "ring_buffer.hpp"
#include "orderbook_1_map.hpp"
#include "orderbook_2_vector.hpp"
#include "orderbook_3_vector_reversed.hpp"
#include "orderbook_4_vector_branchless.hpp"
#include "orderbook_5_vector_likely.hpp"
#include "orderbook_6_vector_linear.hpp"

uint64_t read_tsc() {
    uint32_t lo, hi;
    asm volatile("rdtsc" : "=a"(lo), "=d"(hi));
    return ((uint64_t)hi << 32) | lo;
}

double g_ns_per_cycle = 1.0;

double calibrate_tsc() {
    auto start = std::chrono::high_resolution_clock::now();
    uint64_t start_tsc = read_tsc();
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    uint64_t end_tsc = read_tsc();
    auto end = std::chrono::high_resolution_clock::now();
    double ns = std::chrono::duration<double, std::nano>(end - start).count();
    return ns / (end_tsc - start_tsc);
}

void pin_to_core(int core) {
    cpu_set_t cpuset;
    CPU_ZERO(&cpuset);
    CPU_SET(core, &cpuset);
    sched_setaffinity(0, sizeof(cpuset), &cpuset);
}

enum class Op { Add, Modify, Delete };

struct Event {
    Op op;
    Side side;
    Price price;
    Volume volume;
};

class HeapRand {
    std::vector<std::unique_ptr<char[]>> allocs;
    std::mt19937 gen;
    std::uniform_int_distribution<size_t> size_dist;
    std::uniform_int_distribution<size_t> count_dist;
public:
    HeapRand() : gen(42), size_dist(256, 4096), count_dist(15, 30) {}
    void randomize() {
        size_t num = count_dist(gen);
        for (size_t i = 0; i < num; ++i) {
            size_t sz = size_dist(gen);
            allocs.emplace_back(new char[sz]);
            allocs.back()[0] = static_cast<char>(i);
        }
        if (allocs.size() > 200) {
            size_t remove = allocs.size() * 2 / 3;
            std::vector<size_t> indices;
            for (size_t i = 0; i < allocs.size(); ++i) indices.push_back(i);
            std::shuffle(indices.begin(), indices.end(), gen);
            std::sort(indices.begin(), indices.begin() + remove, std::greater<size_t>());
            for (size_t i = 0; i < remove && i < indices.size(); ++i) {
                allocs.erase(allocs.begin() + indices[i]);
            }
        }
    }
};

template<typename Book>
void bench(const std::vector<Event>& warmup, const std::vector<Event>& test, bool heap_rand, const char* name) {
    hdr_histogram* h;
    hdr_init(1, 1000000000, 3, &h);
    
    Book book("SYMBOL");
    HeapRand hr;
    
    for (const auto& e : warmup) {
        if (heap_rand) hr.randomize();
        if (e.op == Op::Add) book.addOrder(e.side, e.price, e.volume);
        else if (e.op == Op::Modify) book.modifyOrder(e.side, e.price, e.volume);
        else book.deleteOrder(e.side, e.price);
    }
    
    for (const auto& e : test) {
        if (heap_rand) hr.randomize();
        uint64_t start = read_tsc();
        if (e.op == Op::Add) book.addOrder(e.side, e.price, e.volume);
        else if (e.op == Op::Modify) book.modifyOrder(e.side, e.price, e.volume);
        else book.deleteOrder(e.side, e.price);
        uint64_t end = read_tsc();
        hdr_record_value(h, static_cast<int64_t>((end - start) * g_ns_per_cycle));
    }
    
    std::cout << name << ":\n";
    std::cout << "  P50: " << hdr_value_at_percentile(h, 50.0) << " ns\n";
    std::cout << "  P90: " << hdr_value_at_percentile(h, 90.0) << " ns\n";
    std::cout << "  P99: " << hdr_value_at_percentile(h, 99.0) << " ns\n";
    std::cout << "  P99.9: " << hdr_value_at_percentile(h, 99.9) << " ns\n";
    std::cout << "  Max: " << hdr_max(h) << " ns\n";
    std::cout << "  Mean: " << static_cast<int64_t>(hdr_mean(h)) << " ns\n";
    std::cout << "  StdDev: " << static_cast<int64_t>(hdr_stddev(h)) << " ns\n";
    
    hdr_close(h);
}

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

int main(int argc, char** argv) {
    cxxopts::Options options("coinbase_live_bench", "Benchmark orderbooks with live Coinbase data");
    
    options.add_options()
        ("s,symbol", "Trading symbol (e.g., BTC-USD)", cxxopts::value<std::string>()->default_value("BTC-USD"))
        ("c,core", "CPU core to pin to", cxxopts::value<int>()->default_value("4"))
        ("w,warmup", "Number of warmup events to collect", cxxopts::value<size_t>()->default_value("100000"))
        ("t,test", "Number of test events to collect", cxxopts::value<size_t>()->default_value("1000000"))
        ("k,key", "Coinbase API key", cxxopts::value<std::string>()->default_value(""))
        ("secret", "Coinbase API secret", cxxopts::value<std::string>()->default_value(""))
        ("h,help", "Print help");
    
    auto result = options.parse(argc, argv);
    
    if (result.count("help")) {
        std::cout << options.help() << std::endl;
        return 0;
    }
    
    g_ns_per_cycle = calibrate_tsc();
    pin_to_core(result["core"].as<int>());
    
    std::string product_id = result["symbol"].as<std::string>();
    size_t warmup_count = result["warmup"].as<size_t>();
    size_t test_count = result["test"].as<size_t>();
    std::string api_key = result["key"].as<std::string>();
    std::string api_secret = result["secret"].as<std::string>();
    
    if (api_key.empty() || api_secret.empty()) {
        std::ifstream cred_file("credentials.json");
        if (cred_file.is_open()) {
            nlohmann::json creds;
            try {
                cred_file >> creds;
                if (api_key.empty() && creds.contains("api_key")) {
                    api_key = creds["api_key"].get<std::string>();
                }
                if (api_secret.empty() && creds.contains("api_secret")) {
                    api_secret = creds["api_secret"].get<std::string>();
                }
            } catch (const std::exception& e) {
            }
        }
    }
    
    std::transform(product_id.begin(), product_id.end(), product_id.begin(), ::toupper);
    
    std::cout << "Coinbase Live Orderbook Benchmark\n";
    std::cout << "Product ID: " << product_id << "\n";
    std::cout << "Warmup events: " << warmup_count << "\n";
    std::cout << "Test events: " << test_count << "\n";
    std::cout << "Pinned to CPU core " << result["core"].as<int>() << "\n";
    std::cout.flush();
    
    std::cout << "Calibrating TSC...\n";
    std::cout.flush();
    g_ns_per_cycle = calibrate_tsc();
    std::cout << "TSC calibrated: " << g_ns_per_cycle << " ns/cycle\n";
    std::cout.flush();
    
    std::cout << "Creating WebSocket client...\n";
    std::cout.flush();
    CoinbaseWSClient client;
    
    std::cout << "Connecting to Coinbase WebSocket: " << product_id << "\n";
    std::cout.flush();
    
    if (!client.connect(product_id, api_key, api_secret)) {
        return 1;
    }
    
    std::cout << "Connected! Collecting warmup events...\n";
    std::cout.flush();
    
    RingBuffer<Event> event_queue;
    std::vector<Event> warmup_events, test_events;
    size_t total_ops = 0;
    bool collecting_warmup = true;
    bool done_collecting = false;
    
    client.setMessageCallback([&](const std::string& json_msg) {
        if (done_collecting) return;
        
        
        auto ops = CoinbaseToOrderbook::processMessage(json_msg);
        auto events = convertToEvents(ops);
        
        for (const auto& e : events) {
            event_queue.push(e);
        }
    });
    
    size_t consecutive_timeouts = 0;
    const size_t max_timeouts = 100;
    
    while (warmup_events.size() < warmup_count || test_events.size() < test_count) {
        if (!client.isConnected()) {
            if (client.reconnect()) {
                consecutive_timeouts = 0;
            } else {
                int retries = 0;
                while (retries < 5 && !client.isConnected()) {
                    std::this_thread::sleep_for(std::chrono::milliseconds(500));
                    if (client.reconnect()) {
                        consecutive_timeouts = 0;
                        break;
                    }
                    retries++;
                }
                if (!client.isConnected()) {
                    break;
                }
            }
        }
        
        bool had_data = client.process(100);
        
        Event e;
        bool popped_any = false;
        while (event_queue.pop(e)) {
            popped_any = true;
            consecutive_timeouts = 0;
            
            if (collecting_warmup) {
                if (warmup_events.size() < warmup_count) {
                    warmup_events.push_back(e);
                } else {
                    collecting_warmup = false;
                    std::cout << "\nWarmup complete. Collecting test events...\n";
                }
            }
            
            if (!collecting_warmup) {
                if (test_events.size() < test_count) {
                    test_events.push_back(e);
                } else {
                    done_collecting = true;
                    break;
                }
            }
            
            total_ops++;
            if (total_ops % 1000 == 0) {
                size_t collected = collecting_warmup ? warmup_events.size() : 
                                   warmup_events.size() + test_events.size();
                std::cout << "Collected " << collected << " events...\r" << std::flush;
            }
        }
        
        if (!popped_any && !had_data) {
            consecutive_timeouts++;
            if (consecutive_timeouts > max_timeouts) {
                break;
            }
        }
        
        if (done_collecting) break;
    }
    
    client.disconnect();
    
    std::cout << "\nCollection complete!\n";
    std::cout << "Warmup events: " << warmup_events.size() << "\n";
    std::cout << "Test events: " << test_events.size() << "\n\n";
    
    if (warmup_events.empty() || test_events.empty()) {
        if (warmup_events.size() >= 1000) {
            test_events = warmup_events;
            warmup_events.clear();
        } else {
            return 1;
        }
    }
    
    std::cout << "Running benchmarks...\n\n";
    
    bench<Orderbook1Map>(warmup_events, test_events, true, "1. Map");
    bench<Orderbook2Vector>(warmup_events, test_events, false, "2. Vector");
    bench<Orderbook3VectorReversed>(warmup_events, test_events, false, "3. Vector (reversed)");
    bench<Orderbook4VectorBranchless>(warmup_events, test_events, false, "4. Vector (branchless)");
    bench<Orderbook5VectorLikely>(warmup_events, test_events, false, "5. Vector (likely)");
    bench<Orderbook6VectorLinear>(warmup_events, test_events, false, "6. Vector (linear)");
    
    return 0;
}

