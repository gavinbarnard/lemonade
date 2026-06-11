#include "lemon/backends/rpc_manager.h"
#include "lemon/utils/http_client.h"
#include "lemon/utils/json_utils.h"
#include "lemon/utils/path_utils.h"
#include <lemon/utils/aixlog.hpp>
#include <chrono>
#include <thread>
#include <filesystem>
#include <stdexcept>

namespace fs = std::filesystem;

namespace lemon {
namespace backends {

namespace {

// HTTP timeout for secondary node communication (in seconds)
constexpr int HTTP_TIMEOUT_SECONDS = 30;

// Retry configuration
constexpr int MAX_RETRIES = 3;
constexpr int RETRY_DELAY_MS = 500;

// JSON keys for API requests/responses
constexpr const char* JSON_KEY_PORT = "port";
constexpr const char* JSON_KEY_STATUS = "status";
constexpr const char* JSON_KEY_MESSAGE = "message";
constexpr const char* JSON_KEY_RPC_SERVER_PATH = "rpc_server_path";
constexpr const char* JSON_KEY_LOCAL_IP = "local_ip";
constexpr const char* JSON_KEY_REMOTE_IP = "remote_ip";
constexpr const char* JSON_KEY_PORT_BASE = "port_base";

} // anonymous namespace

RPCManager::RPCManager(const std::string& secondary_endpoint)
    : secondary_endpoint_(secondary_endpoint) {
    LOG(DEBUG, "RPCManager") << "Initialized with secondary: " << secondary_endpoint_ << std::endl;
}

RPCManager::~RPCManager() {
    LOG(DEBUG, "RPCManager") << "Destructor - stopping all RPC servers" << std::endl;
    stop_rpc_servers();
}

std::string RPCManager::get_rpc_server_path() const {
    // Try to find rpc-server binary in common locations
    // Priority: builtin > system > backend-specific
    
    // Check if we have a builtin rpc-server
    std::string builtin_path = utils::get_resource_path("resources/rpc-server");
    if (fs::exists(builtin_path)) {
        LOG(DEBUG, "RPCManager") << "Found builtin rpc-server at: " << builtin_path << std::endl;
        return builtin_path;
    }
    
    // Check system path
    std::string system_path = utils::find_executable_in_path("rpc-server");
    if (!system_path.empty()) {
        LOG(DEBUG, "RPCManager") << "Found system rpc-server at: " << system_path << std::endl;
        return system_path;
    }
    
    // Fallback: try to infer from llama-server path
    std::string llama_server_path = utils::find_executable_in_path("llama-server");
    if (!llama_server_path.empty()) {
        // rpc-server is typically in the same directory as llama-server
        fs::path llama_dir = fs::path(llama_server_path).parent_path();
        std::string inferred_path = (llama_dir / "rpc-server").string();
        if (fs::exists(inferred_path)) {
            LOG(DEBUG, "RPCManager") << "Inferred rpc-server path: " << inferred_path << std::endl;
            return inferred_path;
        }
    }
    
    // If still not found, return empty string (caller should handle)
    LOG(WARNING, "RPCManager") << "rpc-server binary not found in any location" << std::endl;
    return "";
}

bool RPCManager::launch_rpc_server(const thunderbolt::ThunderboltLink& link) {
    LOG(INFO, "RPCManager") << "Launching RPC server for link: " << link.interface_name
              << " (local: " << link.local_ip << ", remote: " << link.remote_ip << ")" << std::endl;
    
    // Build request body
    json request = {
        {JSON_KEY_LOCAL_IP, link.local_ip},
        {JSON_KEY_REMOTE_IP, link.remote_ip},
        {JSON_KEY_PORT_BASE, link.port_base}
    };
    
    // Try to get rpc-server path (may fail if not installed)
    std::string rpc_server_path = get_rpc_server_path();
    if (!rpc_server_path.empty()) {
        request[JSON_KEY_RPC_SERVER_PATH] = rpc_server_path;
    }
    
    // POST to secondary node
    int status = http_post("/api/v1/lemonbolts/start-rpc", request);
    
    if (status != 200) {
        LOG(ERROR, "RPCManager") << "Failed to launch RPC server: HTTP " << status << std::endl;
        return false;
    }
    
    // Extract port from response
    // Note: We can't parse response body directly here since http_post returns only status
    // The actual port information is stored in launched_ports_ by the secondary
    
    return true;
}

bool RPCManager::stop_rpc_server(int port) {
    LOG(INFO, "RPCManager") << "Stopping RPC server on port: " << port << std::endl;
    
    // Build request body
    json request = {
        {JSON_KEY_PORT, port}
    };
    
    // POST to secondary node
    int status = http_post("/api/v1/lemonbolts/stop-rpc", request);
    
    if (status != 200) {
        LOG(ERROR, "RPCManager") << "Failed to stop RPC server: HTTP " << status << std::endl;
        return false;
    }
    
    return true;
}

int RPCManager::http_post(const std::string& path, const json& body) {
    std::string url = "http://" + secondary_endpoint_ + path;
    
    LOG(DEBUG, "RPCManager") << "HTTP POST to: " << url << std::endl;
    LOG(DEBUG, "RPCManager") << "Request body: " << body.dump() << std::endl;
    
    // Set headers
    std::map<std::string, std::string> headers = {
        {"Content-Type", "application/json"}
    };
    
    // Convert JSON to string
    std::string body_str = body.dump();
    
    // Make HTTP request with retry logic
    for (int attempt = 1; attempt <= MAX_RETRIES; ++attempt) {
        try {
            auto response = utils::HttpClient::post(url, body_str, headers, HTTP_TIMEOUT_SECONDS);
            
            LOG(DEBUG, "RPCManager") << "HTTP response status: " << response.status_code << std::endl;
            
            if (response.status_code == 200) {
                return response.status_code;
            }
            
            // Non-retryable error
            if (response.status_code >= 400 && response.status_code < 500) {
                LOG(ERROR, "RPCManager") << "Client error: " << response.status_code
                          << ", body: " << response.body << std::endl;
                return response.status_code;
            }
            
            // Retryable error (5xx or connection error)
            if (attempt < MAX_RETRIES) {
                LOG(WARNING, "RPCManager") << "Retry " << attempt << "/" << MAX_RETRIES
                          << " after status: " << response.status_code << std::endl;
                std::this_thread::sleep_for(std::chrono::milliseconds(RETRY_DELAY_MS));
                continue;
            }
            
            LOG(ERROR, "RPCManager") << "Max retries exceeded. Final status: " 
                      << response.status_code << ", body: " << response.body << std::endl;
            return response.status_code;
            
        } catch (const std::exception& e) {
            LOG(ERROR, "RPCManager") << "HTTP exception (attempt " << attempt << "): " << e.what() << std::endl;
            
            if (attempt < MAX_RETRIES) {
                std::this_thread::sleep_for(std::chrono::milliseconds(RETRY_DELAY_MS));
                continue;
            }
            
            LOG(ERROR, "RPCManager") << "Max retries exceeded. Last error: " << e.what() << std::endl;
            return 0; // 0 indicates connection failure
        }
    }
    
    return 0;
}

bool RPCManager::signal_secondary_to_start(const std::vector<thunderbolt::ThunderboltLink>& links) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    LOG(INFO, "RPCManager") << "Starting " << links.size() << " RPC server(s) on secondary: " 
              << secondary_endpoint_ << std::endl;
    
    // Clear previous state
    launched_ports_.clear();
    
    // Launch RPC servers for each link
    for (const auto& link : links) {
        if (!launch_rpc_server(link)) {
            LOG(ERROR, "RPCManager") << "Failed to launch RPC server for link: " 
                      << link.interface_name << std::endl;
            
            // Clean up any launched servers on failure
            for (int port : launched_ports_) {
                stop_rpc_server(port);
            }
            launched_ports_.clear();
            return false;
        }
        
        // Record the port (assuming sequential assignment starting from port_base)
        launched_ports_.push_back(link.port_base);
    }
    
    LOG(INFO, "RPCManager") << "Successfully started " << launched_ports_.size() 
              << " RPC server(s)" << std::endl;
    return true;
}

void RPCManager::stop_rpc_servers() {
    std::lock_guard<std::mutex> lock(mutex_);
    
    if (launched_ports_.empty()) {
        LOG(DEBUG, "RPCManager") << "No RPC servers to stop" << std::endl;
        return;
    }
    
    LOG(INFO, "RPCManager") << "Stopping " << launched_ports_.size() << " RPC server(s)..." << std::endl;
    
    // Stop each RPC server
    for (int port : launched_ports_) {
        stop_rpc_server(port);
    }
    
    launched_ports_.clear();
    LOG(INFO, "RPCManager") << "All RPC servers stopped" << std::endl;
}

std::vector<std::string> RPCManager::get_rpc_endpoints() const {
    std::lock_guard<std::mutex> lock(mutex_);
    
    std::vector<std::string> endpoints;
    endpoints.reserve(launched_ports_.size());
    
    // Extract IP from secondary_endpoint_ (format: "ip:port")
    std::string ip = secondary_endpoint_;
    size_t colon_pos = secondary_endpoint_.find(':');
    if (colon_pos != std::string::npos) {
        ip = secondary_endpoint_.substr(0, colon_pos);
    }
    
    for (int port : launched_ports_) {
        endpoints.push_back(ip + ":" + std::to_string(port));
    }
    
    return endpoints;
}

bool RPCManager::has_active_servers() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return !launched_ports_.empty();
}

} // namespace backends
} // namespace lemon
