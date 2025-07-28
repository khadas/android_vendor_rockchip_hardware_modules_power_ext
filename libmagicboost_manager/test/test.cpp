#include <iostream>
#include <memory>
#include <vector>
#include <string>
#include <thread>
#include <chrono>
#include "MagicBoostManager.h"

using namespace rockchip::power;

int main(int argc, char** argv) {
    std::string configPath = "magic_boost.json";
    if (argc > 1) {
        configPath = argv[1];
    }

    std::cout << "--- Magic Boost Manager Test Client ---" << std::endl;
    std::cout << "Loading config from: " << configPath << std::endl;

    auto manager = std::make_unique<MagicBoostManager>(configPath);
    manager->setDebug(true); // Enable debug logging

    // --- Print Clusters ---
    std::cout << "\n[INFO] Discovered Clusters:" << std::endl;
    const auto& clusters = manager->getClusters();
    if (clusters.empty()) {
        std::cout << "  No clusters found." << std::endl;
    } else {
        for (const auto& cluster_ptr : clusters) {
            std::cout << "  - " << cluster_ptr->toString() << std::endl;
        }
    }

    // --- Print Profiles ---
    std::cout << "\n[INFO] Available Profiles:" << std::endl;
    const auto& profilesMap = manager->getProfiles();
    if (profilesMap.empty()) {
        std::cerr << "[FAIL] No profiles found." << std::endl;
    } else {
        for (const auto& pair : profilesMap) {
            const auto& profile = pair.second;
            std::cout << "  - " << profile.toString() << std::endl;
            for (const auto& node : profile.getNodes()) {
                std::cout << "    - " << node.toString() << std::endl;
            }
        }
    }

    // --- Test Acquire/Release ---
    std::cout << "\n[INFO] Testing acquire/release..." << std::endl;
    Profile gamingProfile;
    if (manager->getProfile("gaming", gamingProfile)) {
        std::cout << "[TEST] Acquiring 'gaming' profile for 1000ms..." << std::endl;
        gamingProfile.acquire(1000);
        
        std::cout << "[TEST] Sleeping for 500ms..." << std::endl;
        std::this_thread::sleep_for(std::chrono::milliseconds(500));

        std::cout << "[TEST] Acquiring 'gaming' profile again for 300ms (should extend)..." << std::endl;
        gamingProfile.acquire(300); // Original timer should continue as 1000ms is longer

        std::cout << "[TEST] Sleeping for 800ms... 'gaming' profile should be auto-released after ~500ms from now." << std::endl;
        std::this_thread::sleep_for(std::chrono::milliseconds(800));
        // At this point, the initial 1000ms lock should have expired.
    } else {
        std::cerr << "[FAIL] Could not find 'gaming' profile." << std::endl;
    }

    Profile benchmarkProfile;
    if (manager->getProfile("benchmark", benchmarkProfile)) {
        std::cout << "\n[TEST] Acquiring 'benchmark' profile for 2000ms..." << std::endl;
        benchmarkProfile.acquire(2000);
        
        std::cout << "[TEST] Sleeping for 300ms..." << std::endl;
        std::this_thread::sleep_for(std::chrono::milliseconds(300));

        std::cout << "[TEST] Manually releasing 'benchmark' profile..." << std::endl;
        benchmarkProfile.release();
        std::cout << "[TEST] 'benchmark' profile released." << std::endl;
    }

    Profile lowestPowerProfile;
    if (manager->getProfile("lowest_power", lowestPowerProfile)) {
        std::cout << "\n[TEST] Acquiring 'lowest_power' profile for 2000ms..." << std::endl;
        lowestPowerProfile.acquire(2000);
    }

    std::cout << "\n--- Test Finished ---" << std::endl;
    std::cout << "Please check system nodes (e.g., cpu scaling_min_freq) to verify state changes." << std::endl;
    
    // Give some time for the manager's timer thread to clean up before exiting
    std::this_thread::sleep_for(std::chrono::milliseconds(1000));

    return 0;
} 