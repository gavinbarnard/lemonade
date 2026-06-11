// Standalone test for lemon::thunderbolt utilities.
// Compile with: g++ -std=c++17 -I src/cpp/include test/cpp/test_thunderbolt_utils.cpp -o thunderbolt_test

#include "lemon/thunderbolt_utils.h"
#include <cstdio>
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

    // Test scan_links (integration test)
    std::printf("\n=== Testing scan_links ===\n");
    std::vector<ThunderboltLink> links = scan_links();
    std::printf("Found %zu Thunderbolt link(s)\n", links.size());

    for (size_t i = 0; i < links.size(); ++i) {
        const auto& link = links[i];
        std::printf("Link %zu:\n", i);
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

    std::printf("\n=== Summary ===\n");
    std::printf("%d/%zu test cases passed\n", static_cast<int>(cases.size() + index_cases.size() - failures), cases.size() + index_cases.size());

    if (links.size() > 0) {
        std::printf("Integration test: Found %zu Thunderbolt link(s)\n", links.size());
    } else {
        std::printf("Integration test: No Thunderbolt links detected (this is expected on systems without Thunderbolt)\n");
    }

    return failures == 0 ? 0 : 1;
}
