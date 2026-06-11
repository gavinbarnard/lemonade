# Stage 03: Backend Implementation

**Goal:** Create LemonboltsServer class extending LlamaCppServer

---

## Tasks

### 1. Create lemonbolts_server.h
Define the LemonboltsServer class:
```cpp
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
    std::vector<std::string> rpc_endpoints_;
    std::unique_ptr<rpc::RPCManager> rpc_manager_;
    static constexpr const char* TENSOR_SPLIT = "50,50";
};
```

### 2. Implement lemonbolts_server.cpp
- [ ] Detect primary vs secondary node role
- [ ] Scan Thunderbolt links on primary
- [ ] Signal secondary to start RPC servers
- [ ] Build RPC endpoints list
- [ ] Calculate tensor split based on link count
- [ ] Call parent load() with modified args
- [ ] Handle unload() to stop RPC servers

### 3. Node Role Detection
- [ ] Detect if running on primary or secondary node
- [ ] Use config to determine role

### 4. RPC Endpoint Management
- [ ] Store RPC endpoints for each Thunderbolt link
- [ ] Manage RPC server lifecycle

### 5. Testing
- [ ] Test primary node load/unload
- [ ] Test secondary node behavior
- [ ] Test with multiple Thunderbolt links
- [ ] Test error handling

---

## Deliverables

- [ ] `lemonbolts_server.h` created
- [ ] `lemonbolts_server.cpp` implemented
- [ ] Unit and integration tests

---

## Dependencies

- stage01: Thunderbolt link discovery
- stage02: RPC manager for secondary communication
