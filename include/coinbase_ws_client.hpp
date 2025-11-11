#pragma once
#include <string>
#include <functional>
#include <memory>

class CoinbaseWSClient {
public:
    using MessageCallback = std::function<void(const std::string&)>;
    
    CoinbaseWSClient();
    ~CoinbaseWSClient();
    
    bool connect(const std::string& product_id, const std::string& api_key = "", const std::string& api_secret = "");
    void disconnect();
    void setMessageCallback(MessageCallback callback);
    bool process(int timeout_ms = 1000);
    bool isConnected() const { return connected_; }
    bool reconnect();

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
    bool connected_;
    MessageCallback callback_;
    
    bool performHandshake(const std::string& host, const std::string& path, const std::string& jwt = "");
    bool sendSubscribeMessage(const std::string& product_id);
};

