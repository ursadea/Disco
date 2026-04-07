\## How DCS-BIOS Export Works



DCS-BIOS has \*\*two separate data flows\*\*:



\- \*\*Sending (commands):\*\* Plain ASCII strings over UDP → `239.255.50.10:7778`

\- \*\*Receiving (exports):\*\* A \*\*binary stream\*\* broadcast over UDP multicast → same address/port, but parsed very differently



The export side uses a compact binary protocol that represents a \*\*64 KB address space\*\*. DCS continuously sends differential updates — only the bytes that changed — packed into frames.



\---



\## The Binary Protocol



Each UDP packet contains one or more \*\*write chunks\*\*, followed by a \*\*sync marker\*\* at the end of every frame.



```

\[ ADDRESS : 2 bytes LE ] \[ COUNT : 2 bytes LE ] \[ DATA : COUNT bytes ]

\[ ADDRESS : 2 bytes LE ] \[ COUNT : 2 bytes LE ] \[ DATA : COUNT bytes ]

...

\[ 0x55 0x55 0x55 0x55 ]  ← sync / end-of-frame marker

```



\- \*\*ADDRESS\*\* — where in the 64 KB space to write

\- \*\*COUNT\*\* — how many bytes follow

\- \*\*DATA\*\* — the raw bytes to write at that address

\- The sync marker is `address=0x5555, count=0x5555` — you detect it by checking for that pattern



Every instrument (airspeed, altitude, HSI, etc.) lives at a \*\*fixed address\*\* defined in the DCS-BIOS JSON definition files for each aircraft module (e.g. `A-10C.json`). Integer outputs are 2 bytes (uint16), strings are N bytes.



\---



\## Step 1 — Find Your Addresses



Open the relevant module JSON from your DCS-BIOS installation, e.g.:

`DCS-BIOS/doc/json/A-10C.json`



Search for the output you want:

```json

"IAS\_TAPE": {

&#x20; "address": 0x1080,

&#x20; "mask": 0xFFFF,

&#x20; "shift\_by": 0,

&#x20; "max\_value": 65535,

&#x20; "description": "Indicated Airspeed Tape"

}

```



Note the \*\*address\*\*, \*\*mask\*\*, and \*\*shift\_by\*\* — you'll need all three to extract the value.



\---



\## Step 2 — Full C++ Implementation



```cpp

\#include <iostream>

\#include <cstring>

\#include <cstdint>

\#include <array>

\#include <unordered\_map>

\#include <functional>

\#include <string>



// --- Platform-specific socket includes ---

\#ifdef \_WIN32

&#x20; #include <winsock2.h>

&#x20; #include <ws2tcpip.h>

&#x20; #pragma comment(lib, "ws2\_32.lib")

&#x20; using socklen\_t = int;

\#else

&#x20; #include <sys/socket.h>

&#x20; #include <netinet/in.h>

&#x20; #include <arpa/inet.h>

&#x20; #include <unistd.h>

&#x20; #define INVALID\_SOCKET -1

&#x20; #define SOCKET int

&#x20; #define closesocket close

\#endif



// ============================================================

//  DCS-BIOS Address Space + Parser

// ============================================================



constexpr size\_t   DCSBIOS\_SPACE\_SIZE = 0x10000; // 64 KB

constexpr uint16\_t SYNC\_ADDRESS       = 0x5555;

constexpr uint16\_t SYNC\_COUNT         = 0x5555;

constexpr uint16\_t DCSBIOS\_MULTICAST\_PORT = 7778;

const char\*        DCSBIOS\_MULTICAST\_IP   = "239.255.50.10";



// Callback type: fired every time a watched address changes

using ChangeCallback = std::function<void(uint16\_t address, uint16\_t newValue)>;



class DcsBiosParser {

public:

&#x20;   DcsBiosParser() {

&#x20;       addressSpace\_.fill(0);

&#x20;   }



&#x20;   // Register interest in a 2-byte integer output.

&#x20;   // callback is called after each frame where the value changed.

&#x20;   void watchInteger(uint16\_t address, uint16\_t mask, uint8\_t shift,

&#x20;                     std::function<void(uint16\_t)> callback)

&#x20;   {

&#x20;       watchers\_\[address].push\_back({ mask, shift, std::move(callback) });

&#x20;   }



&#x20;   // Feed raw UDP payload bytes into the parser.

&#x20;   void processBytes(const uint8\_t\* data, size\_t len) {

&#x20;       for (size\_t i = 0; i < len; ) {

&#x20;           // Need at least 4 bytes for a header

&#x20;           if (i + 4 > len) break;



&#x20;           uint16\_t address = data\[i] | (data\[i+1] << 8);

&#x20;           uint16\_t count   = data\[i+2] | (data\[i+3] << 8);

&#x20;           i += 4;



&#x20;           // Sync marker = end of frame

&#x20;           if (address == SYNC\_ADDRESS \&\& count == SYNC\_COUNT) {

&#x20;               onFrameEnd();

&#x20;               continue;

&#x20;           }



&#x20;           if (i + count > len) break; // malformed, bail



&#x20;           // Write bytes into our address space mirror

&#x20;           for (uint16\_t b = 0; b < count; ++b) {

&#x20;               uint32\_t addr = (uint32\_t)address + b;

&#x20;               if (addr < DCSBIOS\_SPACE\_SIZE)

&#x20;                   addressSpace\_\[addr] = data\[i + b];

&#x20;           }



&#x20;           // Mark all affected aligned 2-byte words as dirty

&#x20;           uint16\_t wordStart = address \& \~1u;          // round down to even

&#x20;           uint16\_t wordEnd   = (address + count + 1) \& \~1u;

&#x20;           for (uint16\_t w = wordStart; w < wordEnd; w += 2)

&#x20;               dirty\_.insert(w);



&#x20;           i += count;

&#x20;       }

&#x20;   }



&#x20;   // Read a raw uint16 from the mirrored address space

&#x20;   uint16\_t readUInt16(uint16\_t address) const {

&#x20;       return (uint16\_t)(addressSpace\_\[address] | (addressSpace\_\[address + 1] << 8));

&#x20;   }



private:

&#x20;   std::array<uint8\_t, DCSBIOS\_SPACE\_SIZE> addressSpace\_;



&#x20;   struct Watcher {

&#x20;       uint16\_t mask;

&#x20;       uint8\_t  shift;

&#x20;       std::function<void(uint16\_t)> callback;

&#x20;   };

&#x20;   std::unordered\_map<uint16\_t, std::vector<Watcher>> watchers\_;

&#x20;   std::unordered\_set<uint16\_t> dirty\_; // words changed this frame



&#x20;   void onFrameEnd() {

&#x20;       for (uint16\_t addr : dirty\_) {

&#x20;           auto it = watchers\_.find(addr);

&#x20;           if (it == watchers\_.end()) continue;



&#x20;           uint16\_t raw = readUInt16(addr);

&#x20;           for (auto\& w : it->second) {

&#x20;               uint16\_t value = (raw \& w.mask) >> w.shift;

&#x20;               w.callback(value);

&#x20;           }

&#x20;       }

&#x20;       dirty\_.clear();

&#x20;   }

};



// ============================================================

//  UDP Multicast Receiver

// ============================================================



SOCKET createMulticastSocket(const char\* multicastIp, uint16\_t port) {

\#ifdef \_WIN32

&#x20;   WSADATA wsaData;

&#x20;   WSAStartup(MAKEWORD(2,2), \&wsaData);

\#endif



&#x20;   SOCKET sock = socket(AF\_INET, SOCK\_DGRAM, IPPROTO\_UDP);

&#x20;   if (sock == INVALID\_SOCKET) throw std::runtime\_error("socket() failed");



&#x20;   // Allow multiple listeners on the same port

&#x20;   int reuse = 1;

&#x20;   setsockopt(sock, SOL\_SOCKET, SO\_REUSEADDR,

&#x20;              reinterpret\_cast<const char\*>(\&reuse), sizeof(reuse));



&#x20;   // Bind to the multicast port on all interfaces

&#x20;   sockaddr\_in localAddr{};

&#x20;   localAddr.sin\_family      = AF\_INET;

&#x20;   localAddr.sin\_port        = htons(port);

&#x20;   localAddr.sin\_addr.s\_addr = INADDR\_ANY;

&#x20;   if (bind(sock, reinterpret\_cast<sockaddr\*>(\&localAddr), sizeof(localAddr)) < 0)

&#x20;       throw std::runtime\_error("bind() failed");



&#x20;   // Join the DCS-BIOS multicast group

&#x20;   ip\_mreq mreq{};

&#x20;   mreq.imr\_multiaddr.s\_addr = inet\_addr(multicastIp);

&#x20;   mreq.imr\_interface.s\_addr = INADDR\_ANY;

&#x20;   setsockopt(sock, IPPROTO\_IP, IP\_ADD\_MEMBERSHIP,

&#x20;              reinterpret\_cast<const char\*>(\&mreq), sizeof(mreq));



&#x20;   return sock;

}



// ============================================================

//  Send a command to DCS-BIOS

// ============================================================



void sendCommand(SOCKET sock, const char\* multicastIp, uint16\_t port,

&#x20;                const std::string\& command)

{

&#x20;   sockaddr\_in dest{};

&#x20;   dest.sin\_family      = AF\_INET;

&#x20;   dest.sin\_port        = htons(port);

&#x20;   dest.sin\_addr.s\_addr = inet\_addr(multicastIp);



&#x20;   sendto(sock, command.c\_str(), (int)command.size(), 0,

&#x20;          reinterpret\_cast<sockaddr\*>(\&dest), sizeof(dest));

}



// ============================================================

//  Main — Wire everything together

// ============================================================



\#include <unordered\_set> // needed for dirty\_ above



int main() {

&#x20;   DcsBiosParser parser;



&#x20;   // --- A-10C Example Addresses (check your module's JSON!) ---

&#x20;   // IAS\_TAPE:  address=0x1080, mask=0xFFFF, shift=0

&#x20;   // BARO\_ALT:  address=0x1082, mask=0xFFFF, shift=0

&#x20;   //

&#x20;   // The raw uint16 value maps 0–65535 to 0–max\_value (e.g. 650 knots).

&#x20;   // Scale: actual = raw / 65535.0 \* max\_value



&#x20;   parser.watchInteger(0x1080, 0xFFFF, 0, \[](uint16\_t raw) {

&#x20;       double knots = raw / 65535.0 \* 650.0; // max\_value from JSON

&#x20;       std::cout << "IAS: " << knots << " kts\\n";

&#x20;   });



&#x20;   parser.watchInteger(0x1082, 0xFFFF, 0, \[](uint16\_t raw) {

&#x20;       double feet = raw / 65535.0 \* 99900.0;

&#x20;       std::cout << "BARO ALT: " << feet << " ft\\n";

&#x20;   });



&#x20;   // Open one socket for both sending and receiving

&#x20;   SOCKET sock = createMulticastSocket(DCSBIOS\_MULTICAST\_IP, DCSBIOS\_MULTICAST\_PORT);



&#x20;   // Example: send a command (same socket, different direction)

&#x20;   // sendCommand(sock, DCSBIOS\_MULTICAST\_IP, DCSBIOS\_MULTICAST\_PORT,

&#x20;   //             "UFC\_MASTER\_CAUTION\_RESET 1\\n");



&#x20;   uint8\_t buf\[65536];

&#x20;   while (true) {

&#x20;       sockaddr\_in sender{};

&#x20;       socklen\_t   senderLen = sizeof(sender);

&#x20;       int received = recvfrom(sock, reinterpret\_cast<char\*>(buf),

&#x20;                               sizeof(buf), 0,

&#x20;                               reinterpret\_cast<sockaddr\*>(\&sender), \&senderLen);

&#x20;       if (received > 0)

&#x20;           parser.processBytes(buf, received);

&#x20;   }



&#x20;   closesocket(sock);

}

```



\---



\## Key Concepts to Remember



\*\*Scaling raw values\*\*



Every integer output packs its range into a `uint16\_t` (0–65535). To get the real-world value:

```cpp

double actual = (raw / 65535.0) \* max\_value;

// e.g. airspeed max\_value = 650 knots, altitude max\_value = 99900 ft

```



\*\*Masked/shifted values\*\*



Some addresses share a word between two instruments using bit masking:

```cpp

// Example: two 8-bit values packed into one 16-bit word

uint16\_t raw  = parser.readUInt16(0x1234);

uint8\_t  low  = (raw \& 0x00FF) >> 0;   // lower byte

uint8\_t  high = (raw \& 0xFF00) >> 8;   // upper byte

```



\*\*String outputs\*\* (for displays like HSI course, scratchpad)



These are N-byte ASCII values at a fixed address — read them byte-by-byte out of the address space mirror rather than using the integer watcher.



\*\*Finding addresses for your aircraft\*\*



1\. Go to your DCS-BIOS folder → `doc/json/<AircraftName>.json`

2\. Search for the instrument name (e.g. `"IAS"`, `"ALT"`, `"HSI"`)

3\. Note `address`, `mask`, `max\_value`, and `shift\_by`



The same parser works for every aircraft — you just swap the addresses.

