# Stage 05: Configuration

**Goal:** Add Lemonbolts configuration to config.json and CLI

---

## Tasks

### 1. Config Extension
- [ ] Add Lemonbolts section to config.json defaults
- [ ] Include pairnode and interfaces options
- [ ] Update config migration for Lemonbolts options

### 2. CLI Commands
- [ ] Add `lemonade config set lemonbolts.pairnode={ip:port}`
- [ ] Add `lemonade config set lemonbolts.interfaces=[list]`
- [ ] Add `lemonade config get lemonbolts.pairnode`
- [ ] Add `lemonade config get lemonbolts.interfaces`

### 3. Recipe Options
- [ ] Update `recipe_options.cpp` with Lemonbolts defaults
- [ ] Add pairnode and interfaces options

### 4. Documentation
- [ ] Document configuration options
- [ ] Add example configurations

### 5. Testing
- [ ] Test config loading with Lemonbolts section
- [ ] Test CLI commands
- [ ] Test recipe options

---

## Deliverables

- [ ] config.json extended
- [ ] CLI commands implemented
- [ ] Recipe options updated
- [ ] Configuration documentation complete

---

## Dependencies

- stage04: Router integration for configuration validation
