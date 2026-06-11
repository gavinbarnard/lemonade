# Stage 02: RPC Manager

**Goal:** Implement HTTP-based RPC server management on secondary node

---

## Tasks

### 1. Create rpc_manager.h
Define the RPCManager class:
```cpp
class RPCManager {
public:
    RPCManager(const std::string& secondary_endpoint);
    bool signal_secondary_to_start(const std::vector<thunderbolt::ThunderboltLink>& links);
    void stop_rpc_servers();
    std::vector<std::string> get_rpc_endpoints() const;
private:
    std::string secondary_endpoint_;
    std::vector<int> launched_ports_;
};
```

### 2. Implement rpc_manager.cpp
- [ ] HTTP client implementation for secondary communication
- [ ] `/api/v1/lemonbolts/start-rpc` endpoint implementation
- [ ] `/api/v1/lemonbolts/stop-rpc` endpoint implementation
- [ ] Health check and confirmation handling
- [ ] Error handling and retry logic

### 3. Secondary Node Support
- [ ] Implement `/api/v1/lemonbolts/start-rpc` endpoint in lemond
- [ ] Implement `/api/v1/lemonbolts/stop-rpc` endpoint in lemond
- [ ] RPC server launch/stop subprocess management

### 4. RPC Server Path Discovery
- [ ] Infer rpc-server path from llama.cpp backend binary
- [ ] Handle multiple backend locations

### 5. Testing
- [ ] Test HTTP communication to secondary
- [ ] Test RPC server launch
- [ ] Test RPC server stop
- [ ] Test error handling

---

## Deliverables

- [ ] `rpc_manager.h` created
- [ ] `rpc_manager.cpp` implemented
- [ ] Secondary lemond endpoints implemented
- [ ] Unit and integration tests

---

## Dependencies

- stage01: Thunderbolt link discovery for link information
