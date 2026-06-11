#pragma once

#include <string>
#include <vector>
#include <memory>
#include <mutex>
#include <lemon/thunderbolt_utils.h>
#include <nlohmann/json.hpp>

namespace lemon {
namespace backends {

using json = nlohmann::json;

/// Manages RPC server instances on secondary nodes via HTTP communication.
/// Used for distributed LLM inference across Thunderbolt-connected nodes.
class RPCManager {
public:
    /// Constructor with secondary node endpoint (IP:port)
    explicit RPCManager(const std::string& secondary_endpoint);
    
    /// Destructor - stops all launched RPC servers
    ~RPCManager();
    
    /// Signal secondary node to start RPC servers for given Thunderbolt links.
    /// Each link gets its own RPC server instance.
    /// @param links Vector of Thunderbolt links to create RPC servers for
    /// @return true if all RPC servers were successfully started
    bool signal_secondary_to_start(const std::vector<thunderbolt::ThunderboltLink>& links);
    
    /// Stop all launched RPC servers on the secondary node
    void stop_rpc_servers();
    
    /// Get list of all launched RPC server endpoints
    /// @return Vector of endpoints in format "ip:port"
    std::vector<std::string> get_rpc_endpoints() const;
    
    /// Get the secondary node endpoint
    /// @return Secondary node endpoint (IP:port)
    std::string get_secondary_endpoint() const { return secondary_endpoint_; }
    
    /// Check if RPC manager has any active servers
    /// @return true if at least one RPC server is active
    bool has_active_servers() const;

private:
    /// HTTP POST request to secondary node
    /// @param path URL path (e.g., "/api/v1/lemonbolts/start-rpc")
    /// @param body JSON request body
    /// @return HTTP response status code
    int http_post(const std::string& path, const json& body);
    
    /// Extract RPC server port from response
    /// @param response JSON response from secondary node
    /// @return RPC server port, or -1 on error
    int extract_rpc_port(const json& response);
    
    /// Launch RPC server on secondary node for a single link
    /// @param link Thunderbolt link configuration
    /// @return true if successful
    bool launch_rpc_server(const thunderbolt::ThunderboltLink& link);
    
    /// Stop RPC server on secondary node
    /// @param port Port number of RPC server to stop
    /// @return true if successful
    bool stop_rpc_server(int port);
    
    /// Infer rpc-server binary path from backend installation
    /// @return Path to rpc-server binary
    std::string get_rpc_server_path() const;
    
    std::string secondary_endpoint_;  ///< Secondary node endpoint (IP:port)
    mutable std::mutex mutex_;        ///< Thread-safety mutex
    std::vector<int> launched_ports_; ///< Ports of launched RPC servers
};

} // namespace backends
} // namespace lemon
