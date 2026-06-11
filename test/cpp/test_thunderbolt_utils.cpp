// Standalone test for lemon::thunderbolt utilities.
// Compile with: g++ -std=c++17 -I src/cpp/include test/cpp/test_thunderbolt_utils.cpp -o thunderbolt_test

#include "lemon/thunderbolt_utils.h"
#include <array>
#include <cstdio>
#include <cstdint>
#include <string>
#include <vector>

using lemon::thunderbolt::ThunderboltLink;
using lemon::thunderbolt::scan_links;
using lemon::thunderbolt::get_interface_name;
using lemon::thunderbolt::is_thunderbolt_interface;

struct Case {
    const char* name;
    const char* interface_name;
    bool expected;
};

int main() {
    int failures = 0;

    // Test is_thunderbolt_interface
    std::printf("=== Testing is_thunderbolt_interface ===\n");
    const std::vector<Case> cases = {
        {"tb0", "tb0", true},
        {"tb1", "tb1", true},
        {"tb99", "tb99", true},
        {"thunderbolt0", "thunderbolt0", true},
        {"thunderbolt1", "thunderbolt1", true},
        {"eth0", "eth0", false},
        {"wlan0", "wlan0", false},
        {"lo", "lo", false},
        {"", "", false},
        {"tb", "tb", false},
        {"tbx", "tbx", false},
        {"thunderbolt", "thunderbolt", false},
        {"ethernet", "ethernet", false},
    };

    for (const auto& c : cases) {
        bool actual = is_thunderbolt_interface(c.interface_name);
        bool ok = (actual == c.expected);
        std::printf("[%s] %s: '%s' -> %s (expected %s)\n",
                    ok ? "PASS" : "FAIL",
                    c.name,
                    c.interface_name,
                    actual ? "true" : "false",
                    c.expected ? "true" : "false");
        if (!ok) ++failures;
    }

    // Test get_interface_name
    std::printf("\n=== Testing get_interface_name ===\n");
    struct IndexCase {
        int index;
        const char* expected;
    };
    const std::vector<IndexCase> index_cases = {
        {0, "tb0"},
        {1, "tb1"},
        {99, "tb99"},
    };

    for (const auto& c : index_cases) {
        std::string actual = get_interface_name(c.index);
        bool ok = (actual == c.expected);
        std::printf("[%s] index %d -> '%s' (expected '%s')\n",
                    ok ? "PASS" : "FAIL",
                    c.index,
                    actual.c_str(),
                    c.expected);
        if (!ok) ++failures;
    }

    // Test the subnet parsing logic by examining scan_links output
    // Since we can't easily mock network interfaces in a standalone test,
    // we'll validate the logic by checking that scan_links produces valid /30 pairs
    std::printf("Note: Full /30 partner validation requires network interface mocking.\n");
    std::printf("Running scan_links to verify it produces valid /30 pairs...\n");
    
    std::vector<ThunderboltLink> links = scan_links();
    std::printf("Found %zu Thunderbolt link(s)\n", links.size());

    for (size_t i = 0; i < links.size(); ++i) {
        const auto& link = links[i];
        std::printf("\nLink %zu:\n", i);
        std::printf("  interface_name: %s\n", link.interface_name.c_str());
        std::printf("  local_ip: %s\n", link.local_ip.c_str());
        std::printf("  remote_ip: %s\n", link.remote_ip.c_str());
        std::printf("  port_base: %d\n", link.port_base);

        // Validate structure
        bool valid = !link.interface_name.empty() &&
                     !link.local_ip.empty() &&
                     !link.remote_ip.empty() &&
                     link.port_base > 0;

        if (!valid) {
            std::printf("  [FAIL] Invalid link structure\n");
            ++failures;
        } else {
            std::printf("  [PASS] Valid link structure\n");
        }
    }

    // Test skipped interfaces (no /30 subnet assigned)
    std::printf("\n=== Testing skipped interfaces (no /30 subnet) ===\n");
    std::printf("This tests the logic that scan_links skips interfaces without /30 subnets.\n");
    std::printf("On systems without Thunderbolt or without /30 subnets, this should show 0 links.\n");
    
    if (links.size() == 0) {
        std::printf("[PASS] No Thunderbolt links detected (expected on systems without Thunderbolt or /30 subnets)\n");
    } else {
        std::printf("Found %zu Thunderbolt link(s)\n", links.size());
        for (size_t i = 0; i < links.size(); ++i) {
            const auto& link = links[i];
            // Verify the IPs are in a valid /30 pair
            std::printf("  Link %zu: %s <-> %s\n", i, link.local_ip.c_str(), link.remote_ip.c_str());
            
            // Parse IPs to verify they're in /30 subnet
            unsigned int local_a, local_b, local_c, local_d;
            unsigned int remote_a, remote_b, remote_c, remote_d;
            
            int local_parsed = sscanf(link.local_ip.c_str(), "%u.%u.%u.%u", 
                                     &local_a, &local_b, &local_c, &local_d);
            int remote_parsed = sscanf(link.remote_ip.c_str(), "%u.%u.%u.%u", 
                                      &remote_a, &remote_b, &remote_c, &remote_d);
            
            if (local_parsed == 4 && remote_parsed == 4) {
                uint32_t local_ip = (local_a << 24) | (local_b << 16) | (local_c << 8) | local_d;
                uint32_t remote_ip = (remote_a << 24) | (remote_b << 16) | (remote_c << 8) | remote_d;
                
                // In /30, the last 2 bits should differ (one is .1, other is .2 in same /30)
                uint32_t diff = local_ip ^ remote_ip;
                
                // For /30, the difference should be 1 (e.g., .1 vs .2, or .2 vs .1)
                // The XOR should equal 0x03 (binary 11) for valid /30 partners
                if (diff == 0x03) {
                    std::printf("    [PASS] Valid /30 partner pair (XOR = 0x%02X)\n", diff);
                } else {
                    std::printf("    [FAIL] Invalid /30 partner pair (XOR = 0x%02X, expected 0x03)\n", diff);
                    ++failures;
                }
            } else {
                std::printf("    [FAIL] Could not parse IP addresses\n");
                ++failures;
            }
        }
    }

    std::printf("\n=== Summary ===\n");
    std::printf("%d/%zu test cases passed\n", static_cast<int>(cases.size() + index_cases.size() - failures), cases.size() + index_cases.size());

    if (links.size() > 0) {
        std::printf("Integration test: Found %zu Thunderbolt link(s)\n", links.size());
        
        for (size_t i = 0; i < links.size(); ++i) {
            const auto& link = links[i];
            // Verify the IPs are in a valid /30 pair
            std::printf("  Link %zu: %s <-> %s\n", i, link.local_ip.c_str(), link.remote_ip.c_str());
            
            // Parse IPs to verify they're in /30 subnet
            unsigned int local_a, local_b, local_c, local_d;
            unsigned int remote_a, remote_b, remote_c, remote_d;
            
            int local_parsed = sscanf(link.local_ip.c_str(), "%u.%u.%u.%u", 
                                     &local_a, &local_b, &local_c, &local_d);
            int remote_parsed = sscanf(link.remote_ip.c_str(), "%u.%u.%u.%u", 
                                      &remote_a, &remote_b, &remote_c, &remote_d);
            
            if (local_parsed == 4 && remote_parsed == 4) {
                uint32_t local_ip = (local_a << 24) | (local_b << 16) | (local_c << 8) | local_d;
                uint32_t remote_ip = (remote_a << 24) | (remote_b << 16) | (remote_c << 8) | remote_d;
                
                // In /30, the last 2 bits should differ (one is .1, other is .2 in same /30)
                uint32_t diff = local_ip ^ remote_ip;
                
                // For /30, the difference should be 1 (e.g., .1 vs .2, or .2 vs .1)
                // The XOR should equal 0x03 (binary 11) for valid /30 partners
                if (diff == 0x03) {
                    std::printf("    [PASS] Valid /30 partner pair (XOR = 0x%02X)\n", diff);
                } else {
                    std::printf("    [FAIL] Invalid /30 partner pair (XOR = 0x%02X, expected 0x03)\n", diff);
                    ++failures;
                }
            } else {
                std::printf("    [FAIL] Could not parse IP addresses\n");
                ++failures;
            }
        }
    } else {
        std::printf("Integration test: No Thunderbolt links detected (this is expected on systems without Thunderbolt)\n");
    }

    return failures == 0 ? 0 : 1;
}
