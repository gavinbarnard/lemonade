# Stage 04: Router Integration

**Goal:** Integrate LemonboltsServer into Router's backend factory

---

## Tasks

### 1. Update Router
- [ ] Modify `router.cpp` to instantiate LemonboltsServer
- [ ] Add recipe routing logic for "lemonbolts"
- [ ] Handle backend version configuration

### 2. Backend Versions
- [ ] Update `backend_versions.json` with RPC server version
- [ ] Add RPC server installation support

### 3. Recipe Integration
- [ ] Ensure "lemonbolts" recipe works with model registry
- [ ] Test model loading with lemonbolts recipe

### 4. Testing
- [ ] Test router creates LemonboltsServer for lemonbolts recipe
- [ ] Test fallback to LlamaCppServer for other recipes
- [ ] Test model loading with lemonbolts recipe

---

## Deliverables

- [ ] Router updated
- [ ] Backend versions configured
- [ ] Integration tests passing

---

## Dependencies

- stage03: LemonboltsServer implementation
