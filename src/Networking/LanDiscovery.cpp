/**
 * @file
 * @brief Implementação multiplataforma (Winsock2/POSIX) de descoberta LAN via UDP broadcast.
 */
#include "nimbo/networking/LanDiscovery.h"

#include "nimbo/core/Logger.h"

#include <algorithm>
#include <cstring>
#include <unordered_map>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")
using SocketHandle = SOCKET;
inline constexpr SocketHandle kInvalidSocket = INVALID_SOCKET;
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
using SocketHandle = int;
inline constexpr SocketHandle kInvalidSocket = -1;
#endif

namespace nimbo::networking {
namespace {

void closeSocket(SocketHandle sock) {
    if (sock == kInvalidSocket) return;
#ifdef _WIN32
    closesocket(sock);
#else
    close(sock);
#endif
}

bool setNonBlocking(SocketHandle sock) {
#ifdef _WIN32
    u_long mode = 1;
    return ioctlsocket(sock, FIONBIO, &mode) == 0;
#else
    const int flags = fcntl(sock, F_GETFL, 0);
    if (flags < 0) return false;
    return fcntl(sock, F_SETFL, flags | O_NONBLOCK) == 0;
#endif
}

#ifdef _WIN32
struct WsaGuard {
    bool ok{false};
    WsaGuard() {
        WSADATA data{};
        ok = (WSAStartup(MAKEWORD(2, 2), &data) == 0);
    }
    ~WsaGuard() {
        if (ok) WSACleanup();
    }
};

bool ensureSocketsReady() {
    static WsaGuard guard;
    return guard.ok;
}
#else
bool ensureSocketsReady() {
    return true;
}
#endif

void appendU16(std::vector<std::uint8_t>& out, std::uint16_t value) {
    out.push_back(static_cast<std::uint8_t>(value & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((value >> 8U) & 0xFFU));
}

void appendU32(std::vector<std::uint8_t>& out, std::uint32_t value) {
    out.push_back(static_cast<std::uint8_t>(value & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((value >> 8U) & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((value >> 16U) & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((value >> 24U) & 0xFFU));
}

bool readU16(const std::vector<std::uint8_t>& in, std::size_t& offset, std::uint16_t& out) {
    if (offset + 2 > in.size()) return false;
    out = static_cast<std::uint16_t>(in[offset]) |
          static_cast<std::uint16_t>(static_cast<std::uint16_t>(in[offset + 1]) << 8U);
    offset += 2;
    return true;
}

bool readU32(const std::vector<std::uint8_t>& in, std::size_t& offset, std::uint32_t& out) {
    if (offset + 4 > in.size()) return false;
    out = static_cast<std::uint32_t>(in[offset]) |
          (static_cast<std::uint32_t>(in[offset + 1]) << 8U) |
          (static_cast<std::uint32_t>(in[offset + 2]) << 16U) |
          (static_cast<std::uint32_t>(in[offset + 3]) << 24U);
    offset += 4;
    return true;
}

} // namespace

std::vector<std::uint8_t> encodeLanBeacon(const LanServerInfo& info) {
    std::vector<std::uint8_t> bytes;
    const std::size_t nameLen = std::min(info.serverName.size(), kMaxLanServerNameLength);
    bytes.reserve(16 + nameLen);
    appendU32(bytes, kLanBeaconMagic);
    appendU16(bytes, kLanBeaconVersion);
    appendU16(bytes, info.gamePort);
    appendU16(bytes, info.playerCount);
    appendU16(bytes, info.maxConnections);
    appendU16(bytes, info.activeSessions);
    appendU16(bytes, static_cast<std::uint16_t>(nameLen));
    bytes.insert(bytes.end(), info.serverName.begin(), info.serverName.begin() + static_cast<std::ptrdiff_t>(nameLen));
    return bytes;
}

bool decodeLanBeacon(const std::vector<std::uint8_t>& bytes, LanServerInfo& outInfo) {
    std::size_t offset = 0;
    std::uint32_t magic = 0;
    std::uint16_t version = 0;
    std::uint16_t nameLen = 0;

    if (!readU32(bytes, offset, magic) || magic != kLanBeaconMagic) return false;
    if (!readU16(bytes, offset, version) || version != kLanBeaconVersion) return false;
    if (!readU16(bytes, offset, outInfo.gamePort)) return false;
    if (!readU16(bytes, offset, outInfo.playerCount)) return false;
    if (!readU16(bytes, offset, outInfo.maxConnections)) return false;
    if (!readU16(bytes, offset, outInfo.activeSessions)) return false;
    if (!readU16(bytes, offset, nameLen)) return false;
    if (nameLen > kMaxLanServerNameLength || offset + nameLen > bytes.size()) return false;

    outInfo.serverName.assign(
        reinterpret_cast<const char*>(bytes.data() + offset),
        static_cast<std::size_t>(nameLen));
    return true;
}

struct LanDiscoveryAdvertiser::Impl {
    SocketHandle sock{kInvalidSocket};
    std::uint16_t discoveryPort{kDefaultLanDiscoveryPort};
};

LanDiscoveryAdvertiser::LanDiscoveryAdvertiser() : impl_(std::make_unique<Impl>()) {}

LanDiscoveryAdvertiser::~LanDiscoveryAdvertiser() {
    stop();
}

bool LanDiscoveryAdvertiser::start(std::uint16_t discoveryPort) {
    stop();
    if (!ensureSocketsReady()) {
        core::logError("LAN Discovery: falha ao inicializar subsistema de sockets.");
        return false;
    }

    SocketHandle sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (sock == kInvalidSocket) {
        core::logError("LAN Discovery: falha ao criar socket UDP de anúncio.");
        return false;
    }

    int enableBroadcast = 1;
    setsockopt(sock, SOL_SOCKET, SO_BROADCAST,
               reinterpret_cast<const char*>(&enableBroadcast), sizeof(enableBroadcast));
    setNonBlocking(sock);

    impl_->sock = sock;
    impl_->discoveryPort = discoveryPort;
    return true;
}

void LanDiscoveryAdvertiser::stop() {
    if (impl_ && impl_->sock != kInvalidSocket) {
        closeSocket(impl_->sock);
        impl_->sock = kInvalidSocket;
    }
}

bool LanDiscoveryAdvertiser::isRunning() const noexcept {
    return impl_ && impl_->sock != kInvalidSocket;
}

bool LanDiscoveryAdvertiser::broadcast(const LanServerInfo& info, std::string_view targetAddress) {
    if (!isRunning()) return false;

    const auto payload = encodeLanBeacon(info);
    sockaddr_in dest{};
    dest.sin_family = AF_INET;
    dest.sin_port = htons(impl_->discoveryPort);

    const std::string addrStr(targetAddress);
    if (inet_pton(AF_INET, addrStr.c_str(), &dest.sin_addr) != 1) {
        return false;
    }

    const auto sent = sendto(
        impl_->sock,
        reinterpret_cast<const char*>(payload.data()),
        static_cast<int>(payload.size()),
        0,
        reinterpret_cast<const sockaddr*>(&dest),
        sizeof(dest));
    return sent == static_cast<int>(payload.size());
}

struct LanDiscoveryBrowser::Impl {
    SocketHandle sock{kInvalidSocket};
    std::unordered_map<std::string, DiscoveredLanServer> servers{};
};

LanDiscoveryBrowser::LanDiscoveryBrowser() : impl_(std::make_unique<Impl>()) {}

LanDiscoveryBrowser::~LanDiscoveryBrowser() {
    stop();
}

bool LanDiscoveryBrowser::start(std::uint16_t discoveryPort) {
    stop();
    if (!ensureSocketsReady()) {
        core::logError("LAN Discovery: falha ao inicializar subsistema de sockets.");
        return false;
    }

    SocketHandle sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (sock == kInvalidSocket) {
        core::logError("LAN Discovery: falha ao criar socket UDP de descoberta.");
        return false;
    }

    int reuse = 1;
    setsockopt(sock, SOL_SOCKET, SO_REUSEADDR,
               reinterpret_cast<const char*>(&reuse), sizeof(reuse));

    sockaddr_in bindAddr{};
    bindAddr.sin_family = AF_INET;
    bindAddr.sin_addr.s_addr = htonl(INADDR_ANY);
    bindAddr.sin_port = htons(discoveryPort);

    if (bind(sock, reinterpret_cast<const sockaddr*>(&bindAddr), sizeof(bindAddr)) != 0) {
        closeSocket(sock);
        core::logError("LAN Discovery: falha ao vincular porta UDP " + std::to_string(discoveryPort) + ".");
        return false;
    }

    setNonBlocking(sock);
    impl_->sock = sock;
    return true;
}

void LanDiscoveryBrowser::stop() {
    if (impl_) {
        if (impl_->sock != kInvalidSocket) {
            closeSocket(impl_->sock);
            impl_->sock = kInvalidSocket;
        }
        impl_->servers.clear();
    }
}

bool LanDiscoveryBrowser::isRunning() const noexcept {
    return impl_ && impl_->sock != kInvalidSocket;
}

void LanDiscoveryBrowser::poll(std::chrono::seconds ttl) {
    if (!isRunning()) return;

    const auto now = std::chrono::steady_clock::now();
    std::vector<std::uint8_t> buffer(512);

    while (true) {
        sockaddr_in sender{};
#ifdef _WIN32
        int senderLen = sizeof(sender);
#else
        socklen_t senderLen = sizeof(sender);
#endif
        const int received = recvfrom(
            impl_->sock,
            reinterpret_cast<char*>(buffer.data()),
            static_cast<int>(buffer.size()),
            0,
            reinterpret_cast<sockaddr*>(&sender),
            &senderLen);
        if (received <= 0) {
            break;
        }

        std::vector<std::uint8_t> packet(buffer.begin(), buffer.begin() + received);
        LanServerInfo info{};
        if (!decodeLanBeacon(packet, info)) {
            continue;
        }

        char ipBuf[INET_ADDRSTRLEN]{};
        if (inet_ntop(AF_INET, &sender.sin_addr, ipBuf, sizeof(ipBuf))) {
            info.address = ipBuf;
        }
        const std::string key = info.address + ":" + std::to_string(info.gamePort);
        impl_->servers[key] = DiscoveredLanServer{std::move(info), now};
    }

    for (auto it = impl_->servers.begin(); it != impl_->servers.end();) {
        if ((now - it->second.lastSeen) > ttl) {
            it = impl_->servers.erase(it);
        } else {
            ++it;
        }
    }
}

std::vector<DiscoveredLanServer> LanDiscoveryBrowser::servers() const {
    std::vector<DiscoveredLanServer> out;
    if (!impl_) return out;
    out.reserve(impl_->servers.size());
    for (const auto& [_, entry] : impl_->servers) {
        out.push_back(entry);
    }
    return out;
}

} // namespace nimbo::networking
