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

/// Calculate partner IP in a /30 subnet given an interface IP.
/// Returns partner IP or empty string if invalid host address (.0 or .3).
static std::string calculate_partner_ip(uint32_t ip_addr) {
    // For /30 subnet, extract network and host portions
    uint32_t mask = (~0U << (32 - 30));  // /30 mask = 0xFFFFFFFC
    uint32_t network = ip_addr & mask;
    uint32_t host_addr = ip_addr & 0x03;  // Last 2 bits
    
    // Valid host addresses are .1 and .2 in each /30 subnet
    // .0 is network, .3 is broadcast
    if (host_addr == 0x00 || host_addr == 0x03) {
        return "";
    }
    
    // Calculate partner address
    uint32_t partner_addr;
    if (host_addr == 0x01) {
        partner_addr = network | 0x02;  // Partner is .2
    } else if (host_addr == 0x02) {
        partner_addr = network | 0x01;  // Partner is .1
    } else {
        return "";
    }
    
    // Convert back to IP string
    struct in_addr addr;
    addr.s_addr = htonl(partner_addr);
    char partner_ip[INET_ADDRSTRLEN];
    inet_ntop(AF_INET, &addr, partner_ip, sizeof(partner_ip));
    
    return std::string(partner_ip);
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
                
                // For /30: .0=network, .1=primary, .2=secondary, .3=broadcast
                // Determine which address we have (1 or 2) and set partner accordingly
                uint32_t host_addr = ipAddr & 0x03;  // Extract last 2 bits
                uint32_t local_addr, remote_addr;
                
                if (host_addr == 0x01) {
                    local_addr = network | 0x01;
                    remote_addr = network | 0x02;
                } else if (host_addr == 0x02) {
                    local_addr = network | 0x02;
                    remote_addr = network | 0x01;
                } else {
                    // Not a valid host address in /30 subnet, skip
                    continue;
                }
                
                struct in_addr local_in_addr, remote_in_addr;
                local_in_addr.s_addr = htonl(local_addr);
                remote_in_addr.s_addr = htonl(remote_addr);
                
                char local_ip_buf[INET_ADDRSTRLEN];
                char ip[INET_ADDRSTRLEN];
                inet_ntop(AF_INET, &sa->sin_addr, ip, sizeof(ip));
                
                uint32_t ipAddr = ntohl(sa->sin_addr.s_addr);
                
                // Use the shared helper to calculate partner IP
                std::string remote_ip = calculate_partner_ip(ipAddr);
                
                if (remote_ip.empty()) {
                    // Not a valid host address in /30 subnet, skip
                    continue;
                }
                
                local_ip = ip;  // local_ip is the interface IP we found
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

        uint32_t ipAddr = ntohl(sa->sin_addr.s_addr);
        
        // Use the shared helper to calculate partner IP
        std::string remote_ip = calculate_partner_ip(ipAddr);
        
        if (remote_ip.empty()) {
            // Not a valid host address in /30 subnet, skip
            std::cerr << "Interface " << interface_name << " has invalid /30 host address, skipping" << std::endl;
            continue;
        }
        
        ThunderboltLink link;
        link.interface_name = interface_name;
        link.local_ip = ip;  // local_ip is the interface IP we found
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
