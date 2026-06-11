# Stage 00: Setup & Discovery - Findings

**Date:** 2026-06-11  
**Branch:** `grb/lemonbolts` ✓

---

## Codebase Review Summary

### 1. WrappedServer Base Class (`src/cpp/include/lemon/wrapped_server.h`)

**Key Observations:**
- Abstract base class for all backend servers
- Implements multi-model support with LRU eviction
- Key methods: `load()`, `unload()`, `chat_completion()`, `completion()`, `responses()`
- Tracks model metadata: `model_name_`, `checkpoint_`, `model_type_`, `device_type_`, `recipe_options_`
- Thread-safe busy state management with `wait_until_not_busy()`

**Reusability for Lemonbolts:**
- `LemonboltsServer` should extend `WrappedServer`
- Can inherit model metadata tracking
- Can inherit LRU eviction support
- Must override all pure virtual methods

---

### 2. Router Backend Factory (`src/cpp/server/router.cpp`)

**Current Pattern:**
```cpp
std::unique_ptr<WrappedServer> Router::create_backend_server(const ModelInfo& model_info) {
    if (model_info.recipe == "whispercpp") {
        new_server = std::make_unique<backends::WhisperServer>(...);
    } else if (model_info.recipe == "flm") {
        new_server = std::make_unique<backends::FastFlowLMServer>(...);
    } else if (model_info.recipe == "ryzenai-llm") {
        // Custom handling for RyzenAI
        auto* ryzenai_server = new RyzenAIServer(...);
        ryzenai_server->set_model_path(model_path);
        new_server.reset(ryzenai_server);
    } else {
        // Default: LlamaCppServer
        new_server = std::make_unique<backends::LlamaCppServer>(...);
    }
    return new_server;
}
```

**Reusability for Lemonbolts:**
- Add `else if (model_info.recipe == "lemonbolts")` branch
- Follow same pattern as other backends
- May need custom initialization (like RyzenAI)

---

### 3. Backend Structure (`src/cpp/include/lemon/backends/`)

**Key Files:**
- `llamacpp_server.h/cpp` — LlamaCppServer (most feature-complete)
- `fastflowlm_server.h/cpp` — FastFlowLMServer (NPU-based)
- `ryzenaiserver.h/cpp` — RyzenAIServer (NPU-based)
- `whisper_server.h/cpp` — WhisperServer (audio)
- `kokoro_server.h/cpp` — KokoroServer (TTS)
- `sd_server.h/cpp` — SDServer (image generation)
- `vllm_server.h/cpp` — VLLMServer (ROCm GPU)
- `moonshine_server.h/cpp` — MoonshineServer (audio)

**Common Pattern:**
```cpp
class LlamaCppServer : public WrappedServer, 
                       public IEmbeddingsServer, 
                       public IRerankingServer, 
                       public ISlotsServer, 
                       public ITokenizerServer {
public:
    static InstallParams get_install_params(const std::string& backend, const std::string& version);
    
    inline static const BackendSpec SPEC = BackendSpec(
        "llamacpp", "llama-server", get_install_params);
    
    LlamaCppServer(const std::string& log_level,
                   ModelManager* model_manager,
                   BackendManager* backend_manager);
    
    void load(...) override;
    void unload() override;
    json chat_completion(const json& request) override;
    json completion(const json& request) override;
    json responses(const json& request) override;
    
    // Capability interfaces...
};
```

**Reusability for Lemonbolts:**
- `LemonboltsServer` should extend `WrappedServer`
- May implement `ICompletionServer` (basic) or additional interfaces
- Need to define `BackendSpec` for auto-install support

---

### 4. Recipe Options System (`src/cpp/include/lemon/recipe_options.h`)

**Key Features:**
- Per-recipe JSON configuration storage
- Inheritance chain: CLI args → model recipe options → config defaults
- `RecipeOptions inherit(const RecipeOptions& options) const`
- `json get_option(const std::string& opt) const`

**Reusability for Lemonbolts:**
- Store Thunderbolt link configuration
- Store remote lemond endpoint (IP:port)
- Store tensor split configuration

---

### 5. Config File (`src/cpp/include/lemon/config_file.h`)

**Structure:**
- Loads from `<cache_dir>/config.json`
- Deep-merges with defaults from `src/cpp/resources/`
- Thread-safe with shared_mutex
- Unknown keys preserved (forward compatibility)

**Reusability for Lemonbolts:**
- Add `lemonbolts` section to config.json
- Store pair node configuration
- Store Thunderbolt interface preferences

---

### 6. Backend Manager & Installation (`src/cpp/include/lemon/backends/backend_utils.h`)

**Key Features:**
- `BackendSpec` struct defines recipe → binary mapping
- Auto-install from GitHub releases
- Support for split archives (multi-part downloads)
- Platform-specific binary detection
- Version pinning via `backend_versions.json`

**Reusability for Lemonbolts:**
- Define `BackendSpec` for `lemonbolts-server` binary
- Auto-install from GitHub (if needed)
- Version management via `backend_versions.json`

---

## Identified Reusable Components

| Component | Reusability | Notes |
|-----------|-------------|-------|
| `WrappedServer` | High | Base class for `LemonboltsServer` |
| `Router::create_backend_server()` | Medium | Add Lemonbolts branch |
| `BackendSpec` | Medium | Define lemonbolts backend spec |
| `RecipeOptions` | High | Store Lemonbolts config |
| `ConfigFile` | High | Add lemonbolts section |
| `ModelManager` | Medium | May need model name resolution |
| `BackendManager` | Medium | May need install logic |
| `ICompletionServer` | High | Primary interface |
| `IEmbeddingsServer` | Low | Only if Lemonbolts supports embeddings |
| `IRerankingServer` | Low | Only if Lemonbolts supports reranking |

---

## New Components Needed

### 1. `thunderbolt_utils.h/cpp`
**Location:** `src/cpp/include/lemon/thunderbolt_utils.h`  
**Purpose:** Thunderbolt link discovery and management

**Functions:**
- `scan_thunderbolt_interfaces()` — Find TB interfaces
- `get_thunderbolt_subnet()` — Extract /30 subnet
- `validate_thunderbolt_link()` — Verify link health

---

### 2. `rpc_manager.h/cpp`
**Location:** `src/cpp/include/lemon/rpc_manager.h`  
**Purpose:** HTTP-based RPC to secondary lemond

**Functions:**
- `launch_rpc_server()` — Start remote lemond instance
- `stop_rpc_server()` — Stop remote lemond instance
- `health_check()` — Verify remote server health
- `send_rpc_request()` — Forward requests to secondary

---

### 3. `LemonboltsServer` class
**Location:** `src/cpp/include/lemon/backends/lemonbolts_server.h`  
**Purpose:** Distributed LLM inference across Thunderbolt link

**Features:**
- Extend `WrappedServer`
- Override `load()`, `unload()`, `chat_completion()`, `completion()`, `responses()`
- Manage remote lemond subprocess
- Calculate tensor splits across nodes

---

## Configuration Structure

### config.json additions:
```json
{
  "lemonbolts": {
    "pair_node": "10.0.0.2:13305",
    "rpc_port": 13306,
    "enabled": true
  }
}
```

### Recipe options:
```json
{
  "lemonbolts": {
    "tensor_split": [60, 40],
    "enable_rpc": true
  }
}
```

---

## Backend Versions (backend_versions.json)

Add:
```json
{
  "lemonbolts": {
    "default": "v0.1.0"
  }
}
```

---

## Next Steps (Stage 01)

1. Create `thunderbolt_utils.h/cpp`
2. Implement interface scanning
3. Implement /30 subnet extraction
4. Add validation logic

---

## Notes

- Branch `grb/lemonbolts` already exists and is active ✓
- No existing Lemonbolts code found (clean slate) ✓
- All core patterns understood ✓
- Ready to implement Stage 01: Network Utilities
