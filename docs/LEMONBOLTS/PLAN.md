# Lemonbolts Implementation Plan

**Status:** Stage 00 Complete, Stage 01 Complete  
**Target Branch:** `grb/lemonbolts`  
**Date:** 2026-06-11

---

## Build Environment

**CMake:** 3.28.3 (apt install cmake)  
**Ninja:** 1.11.1  
**GCC:** 13.3.0  
**Dependencies:** libcurl, libwebsockets, libssl, zlib

---

## Overview

---

## Overview

Lemonbolts enables distributed LLM inference across multiple Lemonade nodes connected via Thunderbolt links. This allows models too large for a single GPU's VRAM to be distributed across multiple devices.

---

## Stages Summary

| Stage | Name | Description | Status |
|-------|------|-------------|--------|
| **stage00** | Setup & Discovery | Create project structure, establish git branch, discover existing code patterns | ✅ Complete |
| **stage01** | Network Utilities | Implement Thunderbolt link detection and scanning utilities | ✅ Complete |
| **stage02** | RPC Manager | Implement HTTP-based RPC server management on secondary node | Not started |
| **stage03** | Backend Implementation | Create LemonboltsServer class extending LlamaCppServer | Not started |
| **stage04** | Router Integration | Integrate LemonboltsServer into Router's backend factory | Not started |
| **stage05** | Configuration | Add Lemonbolts configuration to config.json and CLI | Not started |
| **stage06** | Testing & Documentation | Create integration tests and documentation | Not started |

---

## Implementation Details

### Stage 00: Setup & Discovery ✅ COMPLETE
- Create staging branch `grb/lemonbolts` ✅
- Review existing codebase patterns (llamacpp_server, router, config) ✅
- Identify reusable utilities and patterns ✅
- Document findings in `docs/LEMONBOLTS/stage00_findings.md` ✅

### Stage 01: Network Utilities ✅ IN PROGRESS
- Implement `thunderbolt_utils.h/cpp` for link discovery ✅
- Scan network interfaces matching Thunderbolt patterns ✅
- Extract /30 subnet configurations ✅
- Validate Thunderbolt link interfaces ✅

### Stage 02: RPC Manager
- Implement `rpc_manager.h/cpp` for RPC server management
- HTTP communication to secondary lemond
- Launch/stop rpc-server instances
- Health check and confirmation handling

### Stage 03: Backend Implementation
- Create `LemonboltsServer` class
- Override load/unload methods
- RPC endpoint management
- Tensor split calculation

### Stage 04: Router Integration
- Update Router to instantiate LemonboltsServer
- Recipe routing logic
- Backend version configuration

### Stage 05: Configuration
- Extend config.json with Lemonbolts section
- CLI configuration commands
- Recipe options extension

### Stage 06: Testing & Documentation
- Integration tests for all components
- 2-node setup validation
- Error handling tests
- User documentation
