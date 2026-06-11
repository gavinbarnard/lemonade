# Stage 02: RPC Manager Checklist

**Status:** Not Started  
**Last Updated:** 2026-06-11

---

## Header File
- [ ] `rpc_manager.h` created
- [ ] RPCManager class defined
- [ ] Constructor declared
- [ ] signal_secondary_to_start() declared
- [ ] stop_rpc_servers() declared
- [ ] get_rpc_endpoints() declared

## Implementation
- [ ] `rpc_manager.cpp` created
- [ ] HTTP client implemented
- [ ] `/internal/start-rpc` endpoint implemented
- [ ] `/internal/stop-rpc` endpoint implemented
- [ ] Health check implemented
- [ ] Error handling implemented

## Secondary Node
- [ ] `/internal/start-rpc` endpoint in lemond
- [ ] `/internal/stop-rpc` endpoint in lemond
- [ ] RPC server subprocess management

## Testing
- [ ] HTTP communication tests
- [ ] RPC server launch tests
- [ ] RPC server stop tests
- [ ] Error handling tests

---

## Notes

Add notes here as you progress through this stage.
