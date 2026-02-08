#pragma once

#include <string>
#include <atomic>
#include <thread>
#include <functional>
#include <cstdint>

// Platform-specific socket includes
#ifdef _WIN32
    #define WIN32_LEAN_AND_MEAN
    #include <winsock2.h>
    #include <ws2tcpip.h>
    #pragma comment(lib, "ws2_32.lib")
#else
    #include <sys/socket.h>
    #include <netinet/in.h>
    #include <arpa/inet.h>
    #include <unistd.h>
    #define SOCKET int
    #define INVALID_SOCKET -1
    #define SOCKET_ERROR -1
    #define closesocket close
#endif

namespace jester {

// Forward declaration
class DCSState;

class DCSConnection {
public:
    using DataReceivedCallback = std::function<void(const uint8_t*, size_t)>;
    
    DCSConnection(const std::string& host, int send_port, int receive_port);
    ~DCSConnection();
    
    // Prevent copying
    DCSConnection(const DCSConnection&) = delete;
    DCSConnection& operator=(const DCSConnection&) = delete;
    
    // Connection management
    bool Connect();
    void Disconnect();
    bool IsConnected() const { return connected_; }

    // Command sending (virtual for mocking)
    virtual bool SendCommand(const std::string& control, const std::string& value);
    virtual bool SendRawCommand(const std::string& command);
    
    // Register callback for received data
    void SetDataCallback(DataReceivedCallback callback) { data_callback_ = callback; }
    
private:
    void StartReceiveThread();
    void StopReceiveThread();
    void ReceiveLoop();
    
    bool InitializeSockets();
    void CleanupSockets();
    
    std::string host_;
    int send_port_;
    int receive_port_;
    
    SOCKET send_socket_;
    SOCKET receive_socket_;
    
    std::atomic<bool> connected_;
    std::thread receive_thread_;
    std::atomic<bool> receiving_;
    
    DataReceivedCallback data_callback_;
    
#ifdef _WIN32
    bool wsa_initialized_;
#endif
};

} // namespace jester
