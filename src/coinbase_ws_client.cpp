#include "coinbase_ws_client.hpp"
#include <sys/socket.h>
#include <sys/select.h>
#include <netdb.h>
#include <unistd.h>
#include <fcntl.h>
#include <cstring>
#include <openssl/evp.h>
#include <openssl/bio.h>
#include <openssl/buffer.h>
#include <openssl/ssl.h>
#include <thread>
#include <cstdlib>
#include <chrono>
#include <nlohmann/json.hpp>
#include <algorithm>
#include <vector>

class CoinbaseWSClient::Impl {
public:
    int socket_fd_;
    SSL_CTX* ssl_ctx_;
    SSL* ssl_;
    std::vector<uint8_t> recv_buffer_;
    std::string product_id_;
    std::string api_key_;
    std::string api_secret_;
    
    Impl() : socket_fd_(-1), ssl_ctx_(nullptr), ssl_(nullptr) {}
    
    ~Impl() {
        if (ssl_) SSL_free(ssl_);
        if (ssl_ctx_) SSL_CTX_free(ssl_ctx_);
        if (socket_fd_ >= 0) close(socket_fd_);
    }
};

static std::string base64_encode(const uint8_t* data, size_t len, bool url_safe = false) {
    BIO* b64 = BIO_new(BIO_f_base64());
    BIO_set_flags(b64, BIO_FLAGS_BASE64_NO_NL);
    BIO* bio = BIO_new(BIO_s_mem());
    BIO_push(b64, bio);
    BIO_write(b64, data, len);
    BIO_flush(b64);
    BUF_MEM* buffer_ptr;
    BIO_get_mem_ptr(b64, &buffer_ptr);
    std::string result(buffer_ptr->data, buffer_ptr->length);
    BIO_free_all(b64);
    // JWT requires URL-safe base64: replace +/= with -/_ and remove padding
    if (url_safe) {
        std::replace(result.begin(), result.end(), '+', '-');
        std::replace(result.begin(), result.end(), '/', '_');
        result.erase(std::remove(result.begin(), result.end(), '='), result.end());
    }
    return result;
}

CoinbaseWSClient::CoinbaseWSClient() : impl_(std::make_unique<Impl>()), connected_(false) {}
CoinbaseWSClient::~CoinbaseWSClient() = default;

static std::string generateEd25519Signature(const std::string& private_key, const std::string& message) {
    BIO* bio = BIO_new_mem_buf(private_key.c_str(), private_key.length());
    EVP_PKEY* pkey = PEM_read_bio_PrivateKey(bio, nullptr, nullptr, nullptr);
    BIO_free(bio);
    if (!pkey) return "";
    EVP_MD_CTX* ctx = EVP_MD_CTX_new();
    EVP_DigestSignInit(ctx, nullptr, nullptr, nullptr, pkey);
    size_t sig_len = 0;
    EVP_DigestSign(ctx, nullptr, &sig_len, (const unsigned char*)message.c_str(), message.length());
    std::vector<unsigned char> signature(sig_len);
    EVP_DigestSign(ctx, signature.data(), &sig_len, (const unsigned char*)message.c_str(), message.length());
    EVP_MD_CTX_free(ctx);
    EVP_PKEY_free(pkey);
    return base64_encode(signature.data(), sig_len, true);
}

// Generate JWT for Coinbase auth (header.payload.signature, 60s expiry)
static std::string generateJWT(const std::string& api_key, const std::string& private_key) {
    std::string header = nlohmann::json{{"alg", "EdDSA"}, {"typ", "JWT"}}.dump();
    std::string header_b64 = base64_encode((const uint8_t*)header.c_str(), header.length(), true);
    auto timestamp = std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
    std::string payload = nlohmann::json{
        {"sub", api_key}, {"iss", "coinbase"}, {"nbf", timestamp}, {"exp", timestamp + 60},
        {"aud", nlohmann::json::array({"retail_websocket_api"})}
    }.dump();
    std::string payload_b64 = base64_encode((const uint8_t*)payload.c_str(), payload.length(), true);
    return header_b64 + "." + payload_b64 + "." + generateEd25519Signature(private_key, header_b64 + "." + payload_b64);
}

bool CoinbaseWSClient::connect(const std::string& product_id, const std::string& api_key, const std::string& api_secret) {
    impl_->product_id_ = product_id;
    impl_->api_key_ = api_key;
    impl_->api_secret_ = api_secret;
    
    const std::string host = "advanced-trade-ws.coinbase.com";
    struct addrinfo hints{}, *res;
    hints.ai_family = AF_INET;  // Force IPv4 to avoid routing issues
    hints.ai_socktype = SOCK_STREAM;
    if (getaddrinfo(host.c_str(), "443", &hints, &res) != 0) return false;
    
    impl_->socket_fd_ = socket(AF_INET, SOCK_STREAM, 0);
    bool ok = ::connect(impl_->socket_fd_, res->ai_addr, res->ai_addrlen) >= 0;
    freeaddrinfo(res);
    if (!ok) return false;
    
    impl_->ssl_ctx_ = SSL_CTX_new(TLS_client_method());
    impl_->ssl_ = SSL_new(impl_->ssl_ctx_);
    SSL_set_tlsext_host_name(impl_->ssl_, host.c_str());
    SSL_set_fd(impl_->ssl_, impl_->socket_fd_);
    if (SSL_connect(impl_->ssl_) != 1) return false;
    
    // Switch to non-blocking after handshake to avoid hanging on reads
    fcntl(impl_->socket_fd_, F_SETFL, fcntl(impl_->socket_fd_, F_GETFL, 0) | O_NONBLOCK);
    
    if (!performHandshake(host, "/", generateJWT(api_key, api_secret))) return false;
    if (!sendSubscribeMessage(product_id)) return false;
    
    connected_ = true;
    return true;
}

bool CoinbaseWSClient::sendSubscribeMessage(const std::string& product_id) {
    std::string message = nlohmann::json{{"type", "subscribe"}, {"product_ids", {product_id}}, {"channel", "level2"}}.dump();
    // WebSocket requires client messages to be masked with a random 4-byte key
    uint8_t mask_key[4] = {(uint8_t)rand(), (uint8_t)rand(), (uint8_t)rand(), (uint8_t)rand()};
    // Frame format: FIN+opcode(0x81=text), masked length, mask key
    uint8_t header[6] = {0x81, (uint8_t)(message.length() | 0x80), mask_key[0], mask_key[1], mask_key[2], mask_key[3]};
    SSL_write(impl_->ssl_, header, 6);
    std::vector<uint8_t> masked(message.length());
    for (size_t i = 0; i < message.length(); ++i) masked[i] = message[i] ^ mask_key[i % 4];
    return SSL_write(impl_->ssl_, masked.data(), masked.size()) > 0;
}

bool CoinbaseWSClient::performHandshake(const std::string& host, const std::string& path, const std::string& jwt) {
    // WebSocket handshake with JWT auth. Sec-WebSocket-Key is hardcoded (server only validates format)
    std::string request = "GET " + path + " HTTP/1.1\r\nHost: " + host +
                          "\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==" +
                          "\r\nSec-WebSocket-Version: 13\r\nAuthorization: Bearer " + jwt + "\r\n\r\n";
    SSL_write(impl_->ssl_, request.c_str(), request.length());
    // Wait for server to respond with 101 Switching Protocols
    char buffer[4096];
    for (int i = 0; i < 50; ++i) {
        fd_set read_fds;
        FD_ZERO(&read_fds);
        FD_SET(impl_->socket_fd_, &read_fds);
        timeval timeout{0, 100000};  // 100ms timeout per attempt
        if (select(impl_->socket_fd_ + 1, &read_fds, nullptr, nullptr, &timeout) > 0 && SSL_read(impl_->ssl_, buffer, sizeof(buffer)) > 0) return true;
    }
    return false;
}

void CoinbaseWSClient::disconnect() {
    if (impl_->ssl_) {
        SSL_free(impl_->ssl_);
        impl_->ssl_ = nullptr;
    }
    if (impl_->ssl_ctx_) {
        SSL_CTX_free(impl_->ssl_ctx_);
        impl_->ssl_ctx_ = nullptr;
    }
    if (impl_->socket_fd_ >= 0) {
        close(impl_->socket_fd_);
        impl_->socket_fd_ = -1;
    }
    connected_ = false;
}

bool CoinbaseWSClient::reconnect() {
    disconnect();
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    return connect(impl_->product_id_, impl_->api_key_, impl_->api_secret_);
}

void CoinbaseWSClient::setMessageCallback(MessageCallback callback) {
    callback_ = std::move(callback);
}

bool CoinbaseWSClient::process(int) {
    if (!connected_) return false;
    char buffer[16384];
    int len = SSL_read(impl_->ssl_, buffer, sizeof(buffer));
    if (len <= 0) {
        // WANT_READ/WANT_WRITE are normal for non-blocking sockets
        if (len < 0 && (SSL_get_error(impl_->ssl_, len) == SSL_ERROR_WANT_READ || 
                        SSL_get_error(impl_->ssl_, len) == SSL_ERROR_WANT_WRITE)) return true;
        connected_ = false;
        return false;
    }
    impl_->recv_buffer_.insert(impl_->recv_buffer_.end(), buffer, buffer + len);
    size_t offset = 0;
    const uint8_t* data = impl_->recv_buffer_.data();
    size_t total = impl_->recv_buffer_.size();
    
    // Parse WebSocket frames. Format: opcode + length + payload
    while (offset + 2 <= total) {
        uint8_t opcode = data[offset] & 0x0F;  // 0x1 = text frame
        uint64_t payload_len = data[offset + 1] & 0x7F;
        size_t header_len = 2;
        // Extended payload length encoding
        if (payload_len == 126) {  // Next 2 bytes are length
            if (offset + 4 > total) break;
            payload_len = (data[offset + 2] << 8) | data[offset + 3];
            header_len = 4;
        } else if (payload_len == 127) {  // Next 8 bytes are length
            if (offset + 10 > total) break;
            payload_len = 0;
            for (int i = 0; i < 8; ++i) payload_len = (payload_len << 8) | data[offset + 2 + i];
            header_len = 10;
        }
        if (offset + header_len + payload_len > total) break;  // Incomplete frame
        if (opcode == 0x1 && callback_) {
            callback_(std::string((const char*)(data + offset + header_len), payload_len));
        }
        offset += header_len + payload_len;
    }
    
    if (offset > 0) {
        impl_->recv_buffer_.erase(impl_->recv_buffer_.begin(), impl_->recv_buffer_.begin() + offset);
    }
    
    return true;
}

