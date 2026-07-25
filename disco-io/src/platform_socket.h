#pragma once

// Portable socket abstraction for disco-io.
// Windows: Winsock2 / ws2_32
// Linux:   POSIX sockets

#ifdef _WIN32
    #ifndef WIN32_LEAN_AND_MEAN
    #define WIN32_LEAN_AND_MEAN
    #endif
    #include <winsock2.h>
    #include <ws2tcpip.h>

    namespace disco_io {
        using SocketType = SOCKET;
        constexpr SocketType InvalidSocket = INVALID_SOCKET;
        constexpr int SocketError = SOCKET_ERROR;

        inline bool SocketInit() {
            WSADATA wsaData{};
            return WSAStartup(MAKEWORD(2, 2), &wsaData) == 0;
        }
        inline void SocketCleanup() { WSACleanup(); }
        inline int SocketLastError() { return WSAGetLastError(); }
        inline void CloseSocket(SocketType s) { closesocket(s); }
    }
#else
    #include <sys/socket.h>
    #include <netinet/in.h>
    #include <arpa/inet.h>
    #include <unistd.h>
    #include <errno.h>

    namespace disco_io {
        using SocketType = int;
        constexpr SocketType InvalidSocket = -1;
        constexpr int SocketError = -1;

        inline bool SocketInit() { return true; }
        inline void SocketCleanup() {}
        inline int SocketLastError() { return errno; }
        inline void CloseSocket(SocketType s) { close(s); }
    }
#endif
