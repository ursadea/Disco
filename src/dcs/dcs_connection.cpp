#include "dcs/dcs_connection.h"
#include <iostream>
#include <vector>

namespace jester {

DCSConnection::DCSConnection(const std::string& host, int send_port, int receive_port)
    : host_(host)
    , send_port_(send_port)
    , receive_port_(receive_port)
    , send_socket_(INVALID_SOCKET)
    , receive_socket_(INVALID_SOCKET)
    , connected_(false)
    , receiving_(false)
#ifdef _WIN32
    , wsa_initialized_(false)
#endif
{
}

DCSConnection::~DCSConnection() {
    Disconnect();
}

bool DCSConnection::InitializeSockets() {
#ifdef _WIN32
    if (!wsa_initialized_) {
        WSADATA wsa_data;
        if (WSAStartup(MAKEWORD(2, 2), &wsa_data) != 0) {
            std::cerr << "[DCSConnection] WSAStartup failed\n";
            return false;
        }
        wsa_initialized_ = true;
    }
#endif
    return true;
}

void DCSConnection::CleanupSockets() {
    if (send_socket_ != INVALID_SOCKET) {
        closesocket(send_socket_);
        send_socket_ = INVALID_SOCKET;
    }
    
    if (receive_socket_ != INVALID_SOCKET) {
        closesocket(receive_socket_);
        receive_socket_ = INVALID_SOCKET;
    }
    
#ifdef _WIN32
    if (wsa_initialized_) {
        WSACleanup();
        wsa_initialized_ = false;
    }
#endif
}

bool DCSConnection::Connect() {
    if (connected_) {
        std::cout << "[DCSConnection] Already connected\n";
        return true;
    }
    
    std::cout << "[DCSConnection] Connecting to DCS-BIOS...\n";
    std::cout << "  Host: " << host_ << "\n";
    std::cout << "  Send port: " << send_port_ << "\n";
    std::cout << "  Receive port: " << receive_port_ << "\n";
    
    // Initialize sockets
    if (!InitializeSockets()) {
        return false;
    }
    
    // Create send socket (UDP)
    send_socket_ = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (send_socket_ == INVALID_SOCKET) {
        std::cerr << "[DCSConnection] Failed to create send socket\n";
        CleanupSockets();
        return false;
    }
    
    // Create receive socket (UDP)
    receive_socket_ = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (receive_socket_ == INVALID_SOCKET) {
        std::cerr << "[DCSConnection] Failed to create receive socket\n";
        CleanupSockets();
        return false;
    }
    
    // Bind receive socket to receive port
    sockaddr_in recv_addr{};
    recv_addr.sin_family = AF_INET;
    recv_addr.sin_port = htons(static_cast<u_short>(receive_port_));
    recv_addr.sin_addr.s_addr = INADDR_ANY;
    
    if (bind(receive_socket_, reinterpret_cast<sockaddr*>(&recv_addr), sizeof(recv_addr)) == SOCKET_ERROR) {
#ifdef _WIN32
        std::cerr << "[DCSConnection] Failed to bind receive socket to port " 
                  << receive_port_ << " (Error: " << WSAGetLastError() << ")\n";
#else
        std::cerr << "[DCSConnection] Failed to bind receive socket to port " << receive_port_ << "\n";
#endif
        CleanupSockets();
        return false;
    }
    
    connected_ = true;
    StartReceiveThread();
    
    std::cout << "[DCSConnection] Connected to DCS-BIOS successfully\n";
    return true;
}

void DCSConnection::Disconnect() {
    if (!connected_) {
        return;
    }
    
    std::cout << "[DCSConnection] Disconnecting from DCS-BIOS...\n";
    
    connected_ = false;
    StopReceiveThread();
    CleanupSockets();
    
    std::cout << "[DCSConnection] Disconnected\n";
}

bool DCSConnection::SendCommand(const std::string& control, const std::string& value) {
    if (!connected_) {
        std::cerr << "[DCSConnection] Cannot send command: not connected\n";
        return false;
    }
    
    std::string command = control + " " + value + "\n";
    return SendRawCommand(command);
}

bool DCSConnection::SendRawCommand(const std::string& command) {
    if (!connected_) {
        std::cerr << "[DCSConnection] Cannot send command: not connected\n";
        return false;
    }
    
    sockaddr_in dest_addr{};
    dest_addr.sin_family = AF_INET;
    dest_addr.sin_port = htons(static_cast<u_short>(send_port_));
    
#ifdef _WIN32
    inet_pton(AF_INET, host_.c_str(), &dest_addr.sin_addr);
#else
    inet_pton(AF_INET, host_.c_str(), &dest_addr.sin_addr);
#endif
    
    int sent = sendto(send_socket_, command.c_str(), static_cast<int>(command.length()), 0,
                      reinterpret_cast<sockaddr*>(&dest_addr), sizeof(dest_addr));
    
    if (sent == SOCKET_ERROR) {
#ifdef _WIN32
        std::cerr << "[DCSConnection] Failed to send command (Error: " << WSAGetLastError() << "): " << command;
#else
        std::cerr << "[DCSConnection] Failed to send command: " << command;
#endif
        return false;
    }
    
    std::cout << "[DCSConnection] Sent: " << command;
    return true;
}

void DCSConnection::StartReceiveThread() {
    receiving_ = true;
    receive_thread_ = std::thread(&DCSConnection::ReceiveLoop, this);
}

void DCSConnection::StopReceiveThread() {
    receiving_ = false;
    
    if (receive_thread_.joinable()) {
        receive_thread_.join();
    }
}

void DCSConnection::ReceiveLoop() {
    std::cout << "[DCSConnection] Receive thread started\n";
    
    const size_t BUFFER_SIZE = 4096;
    std::vector<uint8_t> buffer(BUFFER_SIZE);
    
    while (receiving_) {
        int received = recvfrom(receive_socket_,
                               reinterpret_cast<char*>(buffer.data()),
                               static_cast<int>(BUFFER_SIZE), 0,
                               nullptr, nullptr);
        
        if (received > 0) {
            // Call data callback
            if (data_callback_) {
                data_callback_(buffer.data(), static_cast<size_t>(received));
            }
        }
        else if (received == SOCKET_ERROR) {
#ifdef _WIN32
            int error = WSAGetLastError();
            if (error != WSAEWOULDBLOCK && error != WSAEINTR && error != WSAECONNRESET) {
                std::cerr << "[DCSConnection] Socket receive error: " << error << "\n";
                break;
            }
#else
            if (errno != EWOULDBLOCK && errno != EINTR) {
                std::cerr << "[DCSConnection] Socket receive error\n";
                break;
            }
#endif
        }
        
        // Small sleep to prevent busy-waiting
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    
    std::cout << "[DCSConnection] Receive thread stopped\n";
}

} // namespace jester
