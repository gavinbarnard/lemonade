# Stage 00: Setup & Discovery

**Goal:** Establish project structure and discover existing code patterns

---

## Tasks

### 1. Git Branch Setup
- [ ] Create staging branch `grb/lemonbolts`
- [ ] Push branch to remote repository
- [ ] Configure local development environment

### 2. Codebase Review
Review the following files to understand existing patterns:
- [ ] `src/cpp/include/lemon/llamacpp_server.h` - LlamaCppServer implementation
- [ ] `src/cpp/server/router.cpp` - Router backend factory
- [ ] `src/cpp/include/lemon/config_file.h` - Configuration management
- [ ] `src/cpp/server/model_manager.cpp` - Model registry
- [ ] `src/cpp/resources/server_models.json` - Model definitions
- [ ] `src/cpp/resources/backend_versions.json` - Backend versions

### 3. Identify Reusable Components
- [ ] Find network interface scanning utilities
- [ ] Find HTTP client patterns for inter-node communication
- [ ] Find subprocess management patterns
- [ ] Find configuration loading patterns

### 4. Documentation Review
- [ ] Review `docs/api/lemonade.md` for API endpoints
- [ ] Review `docs/api/llamacpp.md` for llama.cpp backend
- [ ] Review existing Thunderbolt networking documentation

### 5. Create Implementation Files
- [ ] Create `src/cpp/include/lemon/thunderbolt_utils.h`
- [ ] Create `src/cpp/include/lemon/rpc_manager.h`
- [ ] Create `src/cpp/include/lemon/backends/lemonbolts_server.h`

---

## Deliverables

- [ ] Staging branch created
- [ ] Codebase review notes documented
- [ ] Reusable components identified
- [ ] Implementation files created

---

## Notes

This stage is about understanding the existing codebase before implementing new features. Take time to understand patterns and architecture.
