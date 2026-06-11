# Stage 01: Network Utilities

**Goal:** Implement Thunderbolt link detection and scanning utilities

---

## Tasks

### 1. Create thunderbolt_utils.h
Define the ThunderboltLink structure and utility functions:
```cpp
struct ThunderboltLink {
    std::string interface_name;
    std::string local_ip;
    std::string remote_ip;
    int port_base;
};

std::vector<ThunderboltLink> scan_links();
std::string get_interface_name(int index);
bool is_thunderbolt_interface(const std::string& interface_name);
```

### 2. Implement thunderbolt_utils.cpp
- [ ] Scan all network interfaces
- [ ] Filter interfaces matching Thunderbolt patterns (tb0, tb1, thunderbolt*)
- [ ] Extract /30 subnet configurations
- [ ] Parse local and remote IP addresses
- [ ] Validate Thunderbolt link interfaces

### 3. Test Link Discovery
- [ ] Test on system with Thunderbolt interfaces
- [ ] Test on system without Thunderbolt interfaces
- [ ] Test error handling for malformed interfaces

### 4. Integration with Existing Code
- [ ] Integrate with config.json for interface preferences
- [ ] Handle interface configuration from config

---

## Deliverables

- [ ] `thunderbolt_utils.h` created
- [ ] `thunderbolt_utils.cpp` implemented
- [ ] Unit tests for link discovery
- [ ] Integration tests with config

---

## Dependencies

- stage00: Codebase review to understand existing patterns
