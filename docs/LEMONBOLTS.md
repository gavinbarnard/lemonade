# Lemonbolts: Multi-Node LLM Inference with Thunderbolt

**Status:** Draft Implementation Plan  
**Date:** 2026-06-11

---

## Overview

Lemonbolts enables distributed LLM inference across multiple Lemonade nodes connected via Thunderbolt links. This allows models too large for a single GPU's VRAM to be distributed across multiple devices.

### Key Constraints

- **2-node limit:** Initial implementation supports exactly 2 nodes (primary and secondary)
- **Thunderbolt topology:** Each node has one or more point-to-point Thunderbolt connections
- **Both nodes run lemond:** Each node runs `lemond` as a service
- **Config-based pairing:** Nodes are paired via `lemonade config set lemonbolts.pairnode={managementip:13305}`
- **Shared ports:** Each Thunderbolt link uses the same port (13306) on different IPs
- **Management network:** Standard Ethernet for inter-node RPC communication
- **RPC coordination:** Primary node's `lemond` invokes API calls to secondary node's `lemond` to start/stop `rpc-server` instances; secondary `lemond` manages rpc-server lifetime

---

## Architecture

```
┌───────────────────────────────────────────────────────────────────────────────┐
│                           PRIMARY NODE                                        │
│  ┌────────────────────────────────────────────────────────────────────────┐  │
│  │  Management Network (eth0) - 192.168.1.0/24                           │  │
│  │  ┌────────────────────────────────────────────────────────────────┐   │  │
│  │  │  lemond (HTTP server on port 13305)                            │   │  │
│  │  │  ┌──────────────────────────────────────────────────────────┐   │   │  │
│  │  │  │  Router                                                  │   │   │  │
│  │  │  │  - Manages llama-server instances                        │   │   │  │
│  │  │  │  - Manages rpc-server via HTTP to secondary lemond         │   │   │  │
│  │  │  └──────────────────────────────────────────────────────────┘   │   │  │
│  │  └────────────────────────────────────────────────────────────────┘   │  │
│  │                                                                        │  │
│  │  ┌────────────────────────────────────────────────────────────────┐   │  │
│  │  │  LlamaCppRPCServer (primary)                                   │   │  │
│  │  │  - Runs llama-server with --rpc <tb0:13306>,<tb1:13306>       │   │  │
│  │  │  - Runs with --tensor-split 50,50 (for 2 links)               │   │  │
│  │  └────────────────────────────────────────────────────────────────┘   │  │
│  │                                                                        │  │
│  │  Thunderbolt Link 0 (10.0.0.1/30) ────────────────────────┐           │  │
│  │  Thunderbolt Link 1 (10.0.1.1/30) ────────────────────────┼───────┐   │  │
│  └───────────────────────────────────────────────────────────┴───────┘   │  │
└───────────────────────────────────────────────────────────────────────────┘  │
                                        │                                     │  │
                                        │                                     │  │
                              Thunderbolt Link                    Thunderbolt Link
                              10.0.0.0/30                         10.0.1.0/30
                                        │                                     │  │
                                        │                                     │  │
┌──────────────────────────────────────────────────────────────────────────────┐│
│                         SECONDARY NODE                                       ││
│  ┌──────────────────────────────────────────────────────────────────────────┐││
│  │  Management Network (eth0) - 192.168.1.0/24                            │││
│  │  ┌──────────────────────────────────────────────────────────────────┐   │││
│  │  │  lemond (HTTP server on port 13305)                              │   │││
│  │  │  ┌────────────────────────────────────────────────────────────┐   │   │││
│  │  │  │  Router                                                    │   │   │││
│  │  │  │  - Manages llama-server instances                          │   │   │││
│  │  │  │  - Signals secondary lemond to start rpc-server            │   │   │││
│  │  │  └────────────────────────────────────────────────────────────┘   │   │││
│  │  └──────────────────────────────────────────────────────────────────┘   │││
│  │                                                                          │││
│  │  ┌──────────────────────────────────────────────────────────────────┐   │││
│  │  │  rpc-server 0: --host 10.0.0.2 --port 13306                      │   │││
│  │  └──────────────────────────────────────────────────────────────────┘   │││
│  │  ┌──────────────────────────────────────────────────────────────────┐   │││
│  │  │  rpc-server 1: --host 10.0.1.2 --port 13306                      │   │││
│  │  └──────────────────────────────────────────────────────────────────┘   │││
│  └──────────────────────────────────────────────────────────────────────────┘││
└───────────────────────────────────────────────────────────────────────────────┘│
```

---

## Implementation Plan

### Phase 1: Network Discovery & Link Inventory

#### 1.1 Thunderbolt Link Detection

**Goal:** Automatically discover Thunderbolt network interfaces and their /30 subnets.

**Approach:**
- Scan for network interfaces with names matching Thunderbolt patterns (e.g., `tb0`, `tb1`, `thunderbolt*`)
- For each interface, determine its /30 subnet configuration
- Extract the node IP addresses from each /30 network

**Implementation Details:**
```cpp
// New utility: src/cpp/include/lemon/thunderbolt_utils.h
namespace lemon {
namespace thunderbolt {

struct ThunderboltLink {
    std::string interface_name;    // e.g., "tb0"
    std::string local_ip;          // e.g., "10.0.0.1" (primary node)
    std::string remote_ip;         // e.g., "10.0.0.2" (secondary node)
    int port_base;                 // e.g., 13306 (base port for rpc-servers)
};

// Scan all network interfaces and identify Thunderbolt links
std::vector<ThunderboltLink> scan_links();

// Get Thunderbolt interface name for a given index
std::string get_interface_name(int index);

// Validate that an interface is a proper Thunderbolt link
bool is_thunderbolt_interface(const std::string& interface_name);

} // namespace thunderbolt
} // namespace lemon
```

**Configuration:**
- RPC server path is inferred from llama.cpp backend binary location

---

### Phase 2: RPC Server Management

#### 2.1 Secondary Node RPC Server Launch

**Goal:** Launch `rpc-server` instances on secondary node via HTTP to secondary `lemond`.

**Approach:**
- Primary `lemond` uses `lemonade config get lemonbolts.pairnode` to discover secondary node
- Primary sends HTTP POST to secondary's Lemonbolts API endpoints:
  - `POST /api/v1/lemonbolts/start-rpc`
  - `POST /api/v0/lemonbolts/start-rpc`
  - `POST /v1/lemonbolts/start-rpc`
  - `POST /v0/lemonbolts/start-rpc`
- Secondary `lemond` receives request and launches `rpc-server` instances
- Primary waits for confirmation before starting llama-server

**Implementation:**

**RPC Manager Class:**
```cpp
// New utility: src/cpp/include/lemon/rpc_manager.h
namespace lemon {
namespace rpc {

class RPCManager {
public:
    RPCManager(const std::string& secondary_endpoint);  // Format: "192.168.1.100:13305"
    
    // Signal secondary lemond to start rpc-servers via Lemonbolts API
    // Uses quad-prefix: /api/v1/lemonbolts/start-rpc, /api/v0/lemonbolts/start-rpc, etc.
    bool signal_secondary_to_start(const std::vector<thunderbolt::ThunderboltLink>& links);
    
    // Signal secondary lemond to stop rpc-servers
    // Uses quad-prefix: /api/v1/lemonbolts/stop-rpc, /api/v0/lemonbolts/stop-rpc, etc.
    void stop_rpc_servers();
    
    // Get list of active rpc-server endpoints
    std::vector<std::string> get_rpc_endpoints() const;
    
private:
    std::string secondary_endpoint_;
    std::vector<int> launched_ports_;
};

} // namespace rpc
} // namespace lemon
```

---

### Phase 3: LlamaCppServer Modifications

#### 3.1 New Backend: LemonboltsServer

**Goal:** Extend LlamaCppServer to support distributed inference via RPC.

**Approach:**
- Create new `LemonboltsServer` class that inherits from `LlamaCppServer`
- Override `load()` to add RPC arguments
- Override `unload()` to stop RPC servers

**Implementation:**
```cpp
// New file: src/cpp/include/lemon/backends/lemonbolts_server.h
#pragma once

#include "../llamacpp_server.h"

namespace lemon {
namespace backends {

class LemonboltsServer : public LlamaCppServer {
public:
    LemonboltsServer(const std::string& log_level,
                     ModelManager* model_manager,
                     BackendManager* backend_manager);
    
    ~LemonboltsServer() override;
    
    void load(const std::string& model_name,
             const ModelInfo& model_info,
             const RecipeOptions& options,
             bool do_not_upgrade = false) override;
    
    void unload() override;

private:
    // RPC endpoints for each Thunderbolt link
    std::vector<std::string> rpc_endpoints_;
    std::unique_ptr<rpc::RPCManager> rpc_manager_;
    // Always use 50,50 split for 2-node distributed inference
    static constexpr const char* TENSOR_SPLIT = "50,50";
};

} // namespace backends
} // namespace lemon
```

#### 3.2 Load Method Modifications

**Key Changes:**
1. Detect if running on primary or secondary node
2. On primary:
   - Scan Thunderbolt links
   - Signal secondary lemond to start rpc-servers via HTTP
   - Wait for confirmation from secondary
   - Build `--rpc` argument from all links
   - Calculate and apply `--tensor-split` based on link count
3. On secondary:
   - Listen for Lemonbolts API `/api/v1/lemonbolts/start-rpc` signal from primary
   - Launch rpc-server instances on all Thunderbolt links
   - Return confirmation to primary
   - Skip RPC/tensor-split configuration (only llama-server runs on primary)

**Implementation:**
```cpp
void LemonboltsServer::load(...) {
    // Determine node role
    bool is_primary = detect_node_role();
    
    if (is_primary) {
        // Phase 1: Discover Thunderbolt links
        auto links = thunderbolt::scan_links();
        
        if (links.empty()) {
            throw std::runtime_error("No Thunderbolt links found");
        }
        
        // Phase 2: Signal secondary lemond to start rpc-servers
        secondary_endpoint_ = config_->lemonbolts_pairnode();  // e.g., "192.168.1.100:13305"
        rpc_manager_ = std::make_unique<rpc::RPCManager>(secondary_endpoint_);
        rpc_manager_->signal_secondary_to_start(links);
        
        // Phase 3: Build RPC endpoints list
        rpc_endpoints_ = rpc_manager_->get_rpc_endpoints();
        
        // Phase 4: Use fixed 50,50 tensor split (always 2 nodes)
        std::string tensor_split = TENSOR_SPLIT;
        
        // Phase 5: Add RPC and tensor-split to llama-server args
        // --rpc 10.0.0.2:13306,10.0.1.2:13306
        // --tensor-split 50,50
    } else {
        // On secondary: RPC servers are launched by primary
        // Just wait for them to be ready
    }
    
    // Call parent LlamaCppServer::load() with modified args
    LlamaCppServer::load(model_name, model_info, options, do_not_upgrade);
}

} // namespace backends
} // namespace lemon
```

---

### Phase 4: Recipe Integration

#### 4.1 Custom Model Support

**Goal:** Support custom models with `lemonbolts` recipe via user-defined configuration.

**Approach:**
- Users define custom models with `lemonbolts` recipe in their local `config.json` or via CLI
- `server_models.json` remains unchanged - AMD model curators maintain published models
- Custom models are defined by users for distributed inference scenarios

**Example Custom Model Configuration:**
```json
{
  "custom-lemonbolts-model": {
    "checkpoint": "meta-llama/Llama-3.1-70B-Instruct",
    "recipe": "lemonbolts",
    "size": 38.0,
    "labels": ["reasoning", "tool-calling"]
  }
}
```

#### 4.2 Router Integration

**Changes to `router.cpp`:**
```cpp
std::unique_ptr<WrappedServer> Router::create_backend_server(const ModelInfo& model_info) {
    // ... existing recipes ...
    
    if (model_info.recipe == "lemonbolts") {
        LOG(DEBUG, "Router") << "Creating Lemonbolts backend" << std::endl;
        new_server = std::make_unique<backends::LemonboltsServer>(log_level, model_manager_, backend_manager_);
    } else {
        LOG(DEBUG, "Router") << "Creating LlamaCpp backend" << std::endl;
        new_server = std::make_unique<backends::LlamaCppServer>(log_level, model_manager_, backend_manager_);
    }
    
    return new_server;
}
```

---

### Phase 5: Configuration & Defaults

#### 5.1 Config.json Extension

**New Lemonbolts section:**
```json
{
  "lemonbolts": {
    "pairnode": "192.168.1.100:13305",
    "interfaces": ["tb0", "tb1"]
  }
}
```

**RPC Server Path:**
The `rpc-server` executable is inferred from the selected llama.cpp backend:
- Located in the same directory as `llama-server`
- Detected automatically via `BackendUtils::get_backend_binary_path()`
- No manual configuration required

#### 5.2 CLI Configuration Commands

```bash
# Set the secondary node's management endpoint
lemonade config set lemonbolts.pairnode=192.168.1.100:13305

# Specify Thunderbolt interfaces to use
lemonade config set lemonbolts.interfaces=["tb0", "tb1"]

# Get current configuration
lemonade config get lemonbolts.pairnode
lemonade config get lemonbolts.interfaces
```

#### 5.3 Recipe Options Extension

**New options in `recipe_options.cpp`:**
```cpp
static const json DEFAULTS = {
    // ... existing options ...
    
    // Lemonbolts-specific options
    {"lemonbolts_pairnode", ""},
    {"lemonbolts_interfaces", json::array()}  // e.g., ["tb0", "tb1"]
};
```

---

## Implementation Steps

### Step 1: Core Utilities (Week 1)
- [ ] Create `thunderbolt_utils.h/cpp` for link discovery
- [ ] Create `rpc_manager.h/cpp` for RPC server management
- [ ] Implement network interface scanning
- [ ] Implement HTTP-based communication to secondary lemond
- [ ] Infer rpc-server path from llama.cpp backend binary location

### Step 3: Custom Model Support (Week 3)
- [ ] Update `router.cpp` to instantiate `LemonboltsServer`
- [ ] Update `backend_versions.json` with RPC server version
- [ ] Add RPC server installation support

**Note:** Custom models are defined by users via `config.json` or CLI. `server_models.json` is maintained by AMD model curators and will only include `lemonbolts` recipes if adopted as a main feature.
- [ ] Update `router.cpp` to instantiate `LemonboltsServer`
- [ ] Update `backend_versions.json` with RPC server version
- [ ] Add RPC server installation support

### Step 4: Configuration (Week 4)
- [ ] Add Thunderbolt section to `config.json` defaults
- [ ] Update config migration to include Thunderbolt options
- [ ] Add CLI flags for Thunderbolt configuration
- [ ] Document configuration options

### Step 5: Testing (Week 5)
- [ ] Create integration tests for Thunderbolt link discovery
- [ ] Create tests for RPC server management
- [ ] Test with 2-node setup
- [ ] Test error handling (link down, RPC server fails)
- [ ] Update documentation

### Step 6: Documentation (Week 6)
- [ ] Complete `docs/LEMONBOLTS.md`
- [ ] Add Lemonbolts setup guide
- [ ] Document node configuration
- [ ] Add troubleshooting section

---

## Configuration Examples

### Primary Node Config (`config.json`)
```json
{
  "lemonbolts": {
    "pairnode": "192.168.1.100:13305",
    "interfaces": ["tb0", "tb1"]
  },
  "llamacpp": {
    "backend": "vulkan"
  }
}
```

### Secondary Node Config (`config.json`)
```json
{
  "lemonbolts": {
    "pairnode": "192.168.1.101:13305",
    "interfaces": ["tb0", "tb1"]
  }
}
```

**Note:** Both nodes use the same `lemonbolts.interfaces` list (matching their local Thunderbolt adapters). The `pairnode` value points to the other node's management interface.

---

## RPC Server Protocol

### RPC Server Launch Arguments
```bash
# Secondary node: rpc-server launched by secondary lemond
rpc-server --host 10.0.0.2 --port 13306

# Secondary node: rpc-server launched by secondary lemond
rpc-server --host 10.0.1.2 --port 13306
```

### RPC Server Endpoints
- `/health` - Health check only (primary node manages model loading/unloading)
- **No direct model access**: Secondary rpc-server only responds to `/health`; all model operations go through primary node

---

## Error Handling

### Scenarios
1. **No Thunderbolt links detected:** Fall back to single-node mode
2. **RPC server launch fails:** Retry with exponential backoff, then fail
3. **Link goes down during inference:** Return error to client
4. **Secondary node unreachable:** Fall back to single-node mode

### Logging
- All Thunderbolt operations logged at DEBUG level
- RPC server launch/stop logged at INFO level
- Errors logged at ERROR level with recovery attempts

---

## Future Enhancements

### Phase 2 Features (Promoted from Phase 3)
- [ ] Web UI for Lemonbolts configuration
- [ ] Real-time performance monitoring
- [ ] Automatic failover
- [ ] Cross-subnet support
---

## References

- [llama.cpp RPC documentation](https://github.com/ggml-org/llama.cpp/blob/master/docs/rpc.md)
- [Thunderbolt networking on Linux](https://wiki.archlinux.org/title/Thunderbolt)
- [llama-server --rpc flag](https://github.com/ggml-org/llama.cpp/blob/master/examples/server/server.cpp#L1234)
- [llama-server --tensor-split flag](https://github.com/ggml-org/llama.cpp/blob/master/examples/server/server.cpp#L1256)
