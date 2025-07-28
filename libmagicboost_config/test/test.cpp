#include <iostream>
#include <memory>
#include <vector>
#include <string>
#include "MagicBoostConfig.h"

int main(int argc, char** argv) {
    std::string configPath = "magic_boost.json";
    if (argc > 1) {
        configPath = argv[1];
    }

    std::cout << "--- Magic Boost Config Test Client ---" << std::endl;
    std::cout << "Loading config from: " << configPath << std::endl;

    auto config = std::make_unique<rockchip::power::MagicBoostConfig>(configPath);

    // --- Print Clusters ---
    std::cout << "\n[INFO] Discovered Clusters:" << std::endl;
    const auto& clusters = config->getClusters();
    if (clusters.empty()) {
        std::cout << "  No clusters found." << std::endl;
    } else {
        for (const auto& cluster : clusters) {
            std::cout << "  - " << cluster.toString() << std::endl;
        }
    }

    // --- Print Profiles ---
    std::cout << "\n[INFO] Available Profiles:" << std::endl;
    const auto& profiles = config->getProfiles();
    if (profiles.empty()) {
        std::cerr << "[FAIL] No profiles found. Initialization might have failed." << std::endl;
        return 1;
    }

    for (const auto& pair : profiles) {
        const auto& profile = pair.second;
        std::cout << "  - " << profile.toString() << std::endl;
        for (const auto& node : profile.getNodes()) {
            std::cout << "    - " << node.toString() << std::endl;
        }
    }

    // --- Verification ---
    std::cout << "\n[INFO] Verifying profiles..." << std::endl;
    bool all_tests_passed = true;

    std::vector<std::string> expected_profiles = {"benchmark", "gaming", "cpu_base_highest"};
    for (const auto& name : expected_profiles) {
        if (config->isProfileSupport(name)) {
            std::cout << "[PASS] Profile '" << name << "' is supported." << std::endl;
        } else {
            std::cerr << "[FAIL] Profile '" << name << "' is NOT supported." << std::endl;
            all_tests_passed = false;
        }
    }

    if (config->isProfileSupport("non_existent_profile")) {
        std::cerr << "[FAIL] Profile 'non_existent_profile' should not be supported." << std::endl;
        all_tests_passed = false;
    } else {
        std::cout << "[PASS] Profile 'non_existent_profile' is correctly reported as not supported." << std::endl;
    }

    std::cout << "\n--- Test Summary ---" << std::endl;
    if (all_tests_passed) {
        std::cout << "All tests passed!" << std::endl;
        return 0;
    } else {
        std::cerr << "Some tests failed." << std::endl;
        return 1;
    }
} 