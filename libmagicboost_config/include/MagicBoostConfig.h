#ifndef VENDOR_ROCKCHIP_HARDWARE_INTERFACES_POWER_MAGICBOOST_CONFIG_H
#define VENDOR_ROCKCHIP_HARDWARE_INTERFACES_POWER_MAGICBOOST_CONFIG_H

#include <string>
#include <vector>
#include <map>
#include <json/json.h>

namespace rockchip {
namespace power {

/**
 * @struct Cluster
 * @brief Holds information about a hardware cluster (e.g., a CPU core cluster).
 *
 * This struct is designed to be extensible for future hardware attributes.
 */
struct Cluster {
    std::string name;       ///< The name of the cluster, e.g., "policy0".
    std::string type;       ///< The type of hardware, e.g., "cpu".
    std::string basePath;   ///< The base sysfs path, e.g., "/sys/devices/system/cpu/cpufreq/policy0".

    ///< A map storing path aliases to their full sysfs paths for extensibility.
    std::map<std::string, std::string> paths;

    ///< Hardware information read from sysfs, e.g., min/max frequencies.
    long minFreq = -1;
    long maxFreq = -1;
};

/**
 * @struct Node
 * @brief Represents a specific action node within a profile.
 */
struct Node {
    std::string name;
    std::string alias;      ///< Alias for the hardware type, e.g., "cpu", "gpu".
    std::string index;      ///< The index of the cluster, "all" or a numeric string.
    std::vector<std::string> path_alias; ///< Path aliases, e.g., "min_path", "max_path".
    std::string value;      ///< The value to write, "min", "max", or a specific value.
};

/**
 * @struct Profile
 * @brief Represents a complete performance profile.
 */
struct Profile {
    std::string name;
    std::string description;
    std::vector<Node> nodes;
    std::vector<std::string> alias; ///< Names of other profiles to link to.
};

/**
 * @class MagicBoostConfig
 * @brief Parses and manages Magic Boost configurations from a JSON file.
 *
 * This class handles loading the configuration, discovering hardware resources
 * like CPU/GPU clusters, and managing performance profiles.
 *
 * @usage
 * @code
 *   // Create an instance, optionally providing a custom config file path.
 *   auto config = std::make_unique<MagicBoostConfig>("/vendor/etc/magic_boost.json");
 *
 *   // Check if a specific profile is supported.
 *   if (config->isProfileSupport("gaming")) {
 *       // ...
 *   }
 *
 *   // Get a list of all available profiles.
 *   std::vector<std::string> profiles = config->getAvailableProfiles();
 * @endcode
 */
class MagicBoostConfig {
public:
    /**
     * @brief Constructor for MagicBoostConfig.
     * @param configPath The path to the JSON configuration file.
     */
    explicit MagicBoostConfig(const std::string& configPath = "/vendor/etc/magic_boost.json");
    ~MagicBoostConfig() = default;

    /**
     * @brief Gets the names of all available profiles.
     * @return A vector of strings containing the profile names.
     */
    std::vector<std::string> getAvailableProfiles();

    /**
     * @brief Checks if a specific profile is supported.
     * @param profileName The name of the profile to check.
     * @return True if the profile is supported, false otherwise.
     */
    bool isProfileSupport(const std::string& profileName);

private:
    void loadConfig(const std::string& configPath);
    void parseHardwareInfo(const Json::Value& hardwareInfo);
    void parseProfiles(const Json::Value& profiles);
    void discoverClusters(const Json::Value& hwInfo);

    bool readValueFromFile(const std::string& path, long& value);
    bool readValueFromFile(const std::string& path, std::string& value);

    std::vector<Cluster> mClusters;
    std::map<std::string, Profile> mProfiles;
    bool mInitialized = false;
};

} // namespace power
} // namespace rockchip

#endif // VENDOR_ROCKCHIP_HARDWARE_INTERFACES_POWER_MAGICBOOST_CONFIG_H 