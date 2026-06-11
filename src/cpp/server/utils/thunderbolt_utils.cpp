#include "lemon/thunderbolt_utils.h"

#include <array>
#include <cerrno>
#include <cstring>
#include <fstream>
#include <iostream>
#include <regex>
#include <sstream>
#include <stdexcept>

#ifdef _WIN32
    #include <winsock2.h>
    #include <ws2tcpip.h>
    #include <iphlpapi.h>
    #pragma comment(lib, "ws2_32.lib")
    #pragma comment(lib, "iphlpapi.lib")
#else
    #include <arpa/inet.h>
    #include <ifaddrs.h>
    #include <net/if.h>
    #include <netinet/in.h>
    #include <sys/socket.h>
    #include <unistd.h>
#endif

namespace lemon {
namespace thunderbolt {

// Thunderbolt interface name patterns
static const std::regex THUNDERBOLT_PATTERN(R"(^(tb\d+|thunderbolt\d+)$)");

bool is_thunderbolt_interface(const std::string& interface_name) {
    return std::regex_match(interface_name, THUNDERBOLT_PATTERN);
}

std::string get_interface_name(int index) {
    return "tb" + std::to_string(index);
}

/// Parse /30 subnet from interface configuration.
/// Returns {local_ip, remote_ip} or empty vector on failure.
static std::array<std::string, 2> parse_thunderbolt_subnet(const std::string& interface_name) {
    std::array<std::string, 2> result = {"", ""};

#ifdef _WIN32
    // Windows implementation using GetAdaptersAddresses
    ULONG bufLen = 15000;
    PIP_ADAPTER_ADDRESSES adapters = nullptr;
    ULONG ret = 0;

    do {
        adapters = (PIP_ADAPTER_ADDRESSES)malloc(bufLen);
        if (!adapters) return result;
        ret = GetAdaptersAddresses(AF_INET, GAA_FLAG_INCLUDE_PREFIX, nullptr, adapters, &bufLen);
        if (ret == ERROR_BUFFER_OVERFLOW) {
            free(adapters);
            adapters = nullptr;
        }
    } while (ret == ERROR_BUFFER_OVERFLOW);

    if (ret != NO_ERROR) {
        if (adapters) free(adapters);
        return result;
    }

    for (auto adapter = adapters; adapter != nullptr; adapter = adapter->Next) {
        if (adapter->OperStatus != IfOperStatusUp) continue;
        
        std::string adapter_name = std::string(adapter->AdapterName);
        
        // Try to match interface name from friendly name or adapter name
        std::wstring wFriendlyName = adapter->FriendlyName;
        std::string friendlyName(wFriendlyName.begin(), wFriendlyName.end());
        
        bool matches = (adapter_name.find("tb") != std::string::npos || 
                       friendlyName.find("Thunderbolt") != std::string::npos);
        
        if (!matches && !is_thunderbolt_interface(adapter_name)) continue;

        for (auto unicast = adapter->FirstUnicastAddress; unicast != nullptr; unicast = unicast->Next) {
            if (unicast->Address.lpSockaddr->sa_family != AF_INET) continue;

            auto sa = (struct sockaddr_in*)unicast->Address.lpSockaddr;
            char ip[INET_ADDRSTRLEN];
            inet_ntop(AF_INET, &sa->sin_addr, ip, sizeof(ip));

            uint32_t ipAddr = ntohl(sa->sin_addr.s_addr);
            uint32_t prefixLength = static_cast<uint32_t>(unicast->OnLinkPrefixLength);
            
            // Only process /30 subnets
            if (prefixLength != 30) continue;

            // For /30, we have 4 addresses: .0 (network), .1 (primary), .2 (secondary), .3 (broadcast)
            // Extract the /30 network base
            uint32_t mask = (~0U << (32 - prefixLength));
            uint32_t network = ipAddr & mask;
            
            // Primary node gets .1, secondary gets .2
            uint32_t local_addr = network | 0x01;
            uint32_t remote_addr = network | 0x02;
            
            struct in_addr local_in_addr, remote_in_addr;
            local_in_addr.s_addr = htonl(local_addr);
            remote_in_addr.s_addr = htonl(remote_addr);
            
            char local_ip[INET_ADDRSTRLEN];
            char remote_ip[INET_ADDRSTRLEN];
            inet_ntop(AF_INET, &local_in_addr, local_ip, sizeof(local_ip));
            inet_ntop(AF_INET, &remote_in_addr, remote_ip, sizeof(remote_ip));
            
            result[0] = local_ip;
            result[1] = remote_ip;
            
            break;
        }
        
        if (result[0] != "") break;
    }

    free(adapters);

#else
    // Unix/Linux implementation using getifaddrs
    struct ifaddrs *ifaddr = nullptr;
    if (getifaddrs(&ifaddr) == -1) {
        std::cerr << "getifaddrs failed: " << strerror(errno) << std::endl;
        return result;
    }

    for (auto ifa = ifaddr; ifa != nullptr; ifa = ifa->ifa_next) {
        if (ifa->ifa_addr == nullptr) continue;
        if (ifa->ifa_addr->sa_family != AF_INET) continue;
        
        if (!is_thunderbolt_interface(ifa->ifa_name)) continue;
        if (!(ifa->ifa_flags & IFF_UP)) continue;

        char ip[INET_ADDRSTRLEN];
        auto sa = (struct sockaddr_in*)ifa->ifa_addr;
        inet_ntop(AF_INET, &sa->sin_addr, ip, sizeof(ip));

        // Get netmask from interface flags
        uint32_t prefixLength = 30; // Thunderbolt links use /30 subnets
        
        uint32_t ipAddr = ntohl(sa->sin_addr.s_addr);
        uint32_t mask = (prefixLength == 0) ? 0U : (~0U << (32 - prefixLength));
        uint32_t network = ipAddr & mask;
        
        // For /30: .0=network, .1=primary, .2=secondary, .3=broadcast
        uint32_t local_addr = network | 0x01;
        uint32_t remote_addr = network | 0x02;
        
        struct in_addr local_in_addr, remote_in_addr;
        local_in_addr.s_addr = htonl(local_addr);
        remote_in_addr.s_addr = htonl(remote_addr);
        
        char local_ip[INET_ADDRSTRLEN];
        char remote_ip[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &local_in_addr, local_ip, sizeof(local_ip));
        inet_ntop(AF_INET, &remote_in_addr, remote_ip, sizeof(remote_ip));
        
        result[0] = local_ip;
        result[1] = remote_ip;
        
        break;
    }

    freeifaddrs(ifaddr);
#endif

    return result;
}

std::vector<ThunderboltLink> scan_links() {
    std::vector<ThunderboltLink> links;
    
#ifdef _WIN32
    // Windows: Scan all adapters and filter for Thunderbolt
    ULONG bufLen = 15000;
    PIP_ADAPTER_ADDRESSES adapters = nullptr;
    ULONG ret = 0;

    do {
        adapters = (PIP_ADAPTER_ADDRESSES)malloc(bufLen);
        if (!adapters) return links;
        ret = GetAdaptersAddresses(AF_INET, GAA_FLAG_INCLUDE_PREFIX, nullptr, adapters, &bufLen);
        if (ret == ERROR_BUFFER_OVERFLOW) {
            free(adapters);
            adapters = nullptr;
        }
    } while (ret == ERROR_BUFFER_OVERFLOW);

    if (ret != NO_ERROR) {
        if (adapters) free(adapters);
        return links;
    }

    int link_index = 0;
    for (auto adapter = adapters; adapter != nullptr; adapter = adapter->Next) {
        if (adapter->OperStatus != IfOperStatusUp) continue;
        
        std::string adapter_name = std::string(adapter->AdapterName);
        
        // Check if this is a Thunderbolt interface
        bool is_thunderbolt = false;
        std::wstring wFriendlyName = adapter->FriendlyName;
        std::string friendlyName(wFriendlyName.begin(), wFriendlyName.end());
        
        if (is_thunderbolt_interface(adapter_name)) {
            is_thunderbolt = true;
        } else if (friendlyName.find("Thunderbolt") != std::string::npos) {
            // Create a synthetic interface name based on index
            adapter_name = "tb" + std::to_string(link_index);
            is_thunderbolt = true;
        }
        
        if (!is_thunderbolt) continue;

        // Find a /30 subnet configuration
        std::string local_ip, remote_ip;
        for (auto unicast = adapter->FirstUnicastAddress; unicast != nullptr; unicast = unicast->Next) {
            if (unicast->Address.lpSockaddr->sa_family != AF_INET) continue;

            auto sa = (struct sockaddr_in*)unicast->Address.lpSockaddr;
            uint32_t prefixLength = static_cast<uint32_t>(unicast->OnLinkPrefixLength);
            
            if (prefixLength == 30) {
                char ip[INET_ADDRSTRLEN];
                inet_ntop(AF_INET, &sa->sin_addr, ip, sizeof(ip));
                
                uint32_t ipAddr = ntohl(sa->sin_addr.s_addr);
                uint32_t mask = (~0U << (32 - prefixLength));
                uint32_t network = ipAddr & mask;
                
                uint32_t local_addr = network | 0x01;
                uint32_t remote_addr = network | 0x02;
                
                struct in_addr local_in_addr, remote_in_addr;
                local_in_addr.s_addr = htonl(local_addr);
                remote_in_addr.s_addr = htonl(remote_addr);
                
                char local_ip_buf[INET_ADDRSTRLEN];
                char remote_ip_buf[INET_ADDRSTRLEN];
                inet_ntop(AF_INET, &local_in_addr, local_ip_buf, sizeof(local_ip_buf));
                inet_ntop(AF_INET, &remote_in_addr, remote_ip_buf, sizeof(remote_ip_buf));
                
                local_ip = local_ip_buf;
                remote_ip = remote_ip_buf;
                break;
            }
        }

        if (!local_ip.empty()) {
            ThunderboltLink link;
            link.interface_name = adapter_name;
            link.local_ip = local_ip;
            link.remote_ip = remote_ip;
            link.port_base = 13306;  // Default RPC server port
            links.push_back(link);
        }
        
        link_index++;
    }

    free(adapters);

#else
    // Unix/Linux: Scan all interfaces and filter for Thunderbolt
    struct ifaddrs *ifaddr = nullptr;
    if (getifaddrs(&ifaddr) == -1) {
        std::cerr << "getifaddrs failed: " << strerror(errno) << std::endl;
        return links;
    }

    // Track which interfaces we've already processed
    std::vector<std::string> processed_interfaces;

    for (auto ifa = ifaddr; ifa != nullptr; ifa = ifa->ifa_next) {
        if (ifa->ifa_addr == nullptr) continue;
        if (ifa->ifa_addr->sa_family != AF_INET) continue;
        
        std::string interface_name = ifa->ifa_name;
        
        // Skip if not a Thunderbolt interface
        if (!is_thunderbolt_interface(interface_name)) continue;
        
        // Skip if already processed (avoid duplicates)
        bool already_processed = false;
        for (const auto& processed : processed_interfaces) {
            if (processed == interface_name) {
                already_processed = true;
                break;
            }
        }
        if (already_processed) continue;
        
        // Skip if interface is not up
        if (!(ifa->ifa_flags & IFF_UP)) {
            std::cerr << "Interface " << interface_name << " is not up, skipping" << std::endl;
            continue;
        }

        // Get IP address
        char ip[INET_ADDRSTRLEN];
        auto sa = (struct sockaddr_in*)ifa->ifa_addr;
        inet_ntop(AF_INET, &sa->sin_addr, ip, sizeof(ip));

        // For Thunderbolt links, assume /30 subnet
        uint32_t prefixLength = 30;
        
        uint32_t ipAddr = ntohl(sa->sin_addr.s_addr);
        uint32_t mask = (~0U << (32 - prefixLength));
        uint32_t network = ipAddr & mask;
        
        // For /30: .0=network, .1=primary, .2=secondary, .3=broadcast
        uint32_t local_addr = network | 0x01;
        uint32_t remote_addr = network | 0x02;
        
        struct in_addr local_in_addr, remote_in_addr;
        local_in_addr.s_addr = htonl(local_addr);
        remote_in_addr.s_addr = htonl(remote_addr);
        
        char local_ip[INET_ADDRSTRLEN];
        char remote_ip[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &local_in_addr, local_ip, sizeof(local_ip));
        inet_ntop(AF_INET, &remote_in_addr, remote_ip, sizeof(remote_ip));

        ThunderboltLink link;
        link.interface_name = interface_name;
        link.local_ip = local_ip;
        link.remote_ip = remote_ip;
        link.port_base = 13306;  // Default RPC server port
        links.push_back(link);
        
        processed_interfaces.push_back(interface_name);
    }

    freeifaddrs(ifaddr);
#endif

    return links;
}

} // namespace thunderbolt
} // namespace lemon
