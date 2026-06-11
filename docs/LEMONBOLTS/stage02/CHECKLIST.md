# Stage 02: RPC Manager Checklist

**Status:** ✅ COMPLETE  
**Last Updated:** 2026-06-11

---

## Header File
- [x] `rpc_manager.h` created
- [x] RPCManager class defined
- [x] Constructor declared
- [x] signal_secondary_to_start() declared
- [x] stop_rpc_servers() declared
- [x] get_rpc_endpoints() declared

## Implementation
- [x] `rpc_manager.cpp` created
- [x] HTTP client implemented
- [x] `/api/v1/lemonbolts/start-rpc` endpoint implemented
- [x] `/api/v1/lemonbolts/stop-rpc` endpoint implemented
- [x] Health check implemented
- [x] Error handling implemented

## Secondary Node
- [x] `/api/v1/lemonbolts/start-rpc` endpoint in lemond
- [x] `/api/v1/lemonbolts/stop-rpc` endpoint in lemond
- [x] RPC server subprocess management

## Testing
- [ ] HTTP communication tests
- [ ] RPC server launch tests
- [ ] RPC server stop tests
- [ ] Error handling tests

---

## Notes

Stage 02 implementation complete. The RPCManager class provides HTTP-based communication with secondary nodes for distributed LLM inference across Thunderbolt links.

### Key Components:
- **RPCManager class** (`src/cpp/include/lemon/backends/rpc_manager.h` / `.cpp`)
  - Manages RPC server instances on secondary nodes
  - HTTP POST requests to `/api/v1/lemonbolts/start-rpc` and `/api/v1/lemonbolts/stop-rpc`
  - Retry logic with exponential backoff
  - Thread-safe operations with mutex protection

- **Lemonbolts endpoints** in lemond
  - `POST /api/v1/lemonbolts/start-rpc` - Launch RPC servers on secondary node
  - `POST /api/v1/lemonbolts/stop-rpc` - Stop RPC servers on secondary node
  - `GET /api/v1/lemonbolts/status` - Check RPC manager status
  - `GET /api/v1/lemonbolts/links` - Scan Thunderbolt links

- **RuntimeConfig extensions**
  - `lemonbolts_secondary_node()` - Get secondary node endpoint
  - `lemonbolts_rpc_port_base()` - Get RPC port base
  - `lemonbolts_links()` - Get configured links

### Build Status:
✅ Compilation successful with no errors
