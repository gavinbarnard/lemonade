#ifndef THUNDERBOLT_UTILS_H
#define THUNDERBOLT_UTILS_H

#include <string>
#include <vector>

namespace lemon {
namespace thunderbolt {

/// Represents a point-to-point Thunderbolt link between two nodes.
struct ThunderboltLink {
    std::string interface_name;    ///< e.g., "tb0", "tb1"
    std::string local_ip;          ///< Local node IP in /30 subnet (e.g., "10.0.0.1")
    std::string remote_ip;         ///< Remote node IP in /30 subnet (e.g., "10.0.0.2")
    int port_base;                 ///< Base port for RPC servers (default: 13306)
};

/// Scan all network interfaces and identify Thunderbolt links.
/// Returns a vector of ThunderboltLink structures for each detected link.
std::vector<ThunderboltLink> scan_links();

/// Get Thunderbolt interface name for a given index (0-based).
/// Returns interface name like "tb0" for index 0.
std::string get_interface_name(int index);

/// Validate that an interface is a proper Thunderbolt link.
/// Checks if interface name matches Thunderbolt patterns (tb*, thunderbolt*).
bool is_thunderbolt_interface(const std::string& interface_name);

} // namespace thunderbolt
} // namespace lemon

#endif // THUNDERBOLT_UTILS_H
