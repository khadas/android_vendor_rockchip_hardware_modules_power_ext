#ifndef VENDOR_ROCKCHIP_HARDWARE_INTERFACES_POWER_MAGICBOOST_CONFIG_H
#define VENDOR_ROCKCHIP_HARDWARE_INTERFACES_POWER_MAGICBOOST_CONFIG_H

#include <string>
#include <vector>
#include <map>
#include <json/json.h>

namespace rockchip {
namespace power {

class MagicBoostConfig; // Forward declaration

/**
 * @class Cluster
 * @brief Holds information about a hardware cluster (e.g., a CPU core cluster).
 */
class Cluster {
public:
    const std::string& getName() const { return mName; }
    const std::string& getType() const { return mType; }
    const std::string& getBasePath() const { return mBasePath; }
    const std::map<std::string, std::string>& getPaths() const { return mPaths; }
    long getMinFreq() const { return mMinFreq; }
    long getMaxFreq() const { return mMaxFreq; }

    std::string toString() const;

private:
    friend class MagicBoostConfig; // Allow MagicBoostConfig to populate private members
    std::string mName;
    std::string mType;
    std::string mBasePath;
    std::map<std::string, std::string> mPaths;
    long mMinFreq = -1;
    long mMaxFreq = -1;
};

/**
 * @class Node
 * @brief Represents a specific action node within a profile.
 */
class Node {
public:
    const std::string& getName() const { return mName; }
    const std::string& getAlias() const { return mAlias; }
    const std::string& getIndex() const { return mIndex; }
    const std::vector<std::string>& getPathAlias() const { return mPathAlias; }
    const std::string& getValue() const { return mValue; }

    std::string toString() const;

private:
    friend class MagicBoostConfig;
    std::string mName;
    std::string mAlias;
    std::string mIndex;
    std::vector<std::string> mPathAlias;
    std::string mValue;
};

/**
 * @class Profile
 * @brief Represents a complete performance profile.
 */
class Profile {
public:
    const std::string& getName() const { return mName; }
    const std::string& getDescription() const { return mDescription; }
    const std::vector<Node>& getNodes() const { return mNodes; }
    const std::vector<std::string>& getAlias() const { return mAlias; }

    std::string toString() const;

private:
    friend class MagicBoostConfig;
    std::string mName;
    std::string mDescription;
    std::vector<Node> mNodes;
    std::vector<std::string> mAlias;
};

/**
 * @class MagicBoostConfig
 * @brief Parses and manages Magic Boost configurations from a JSON file.
 */
class MagicBoostConfig {
public:
    explicit MagicBoostConfig(const std::string& configPath = "/vendor/etc/magic_boost.json");
    ~MagicBoostConfig() = default;

    std::vector<std::string> getAvailableProfiles();
    bool isProfileSupport(const std::string& profileName);

    /**
     * @brief Gets all discovered hardware clusters.
     * @return A const reference to the vector of clusters.
     */
    const std::vector<Cluster>& getClusters() const { return mClusters; }

    /**
     * @brief Gets all parsed profiles.
     * @return A const reference to the map of profiles.
     */
    const std::map<std::string, Profile>& getProfiles() const { return mProfiles; }

    /**
     * @brief Gets a specific profile by its name.
     * @param name The name of the profile to find.
     * @param profile Output parameter to store the found profile.
     * @return True if the profile was found, false otherwise.
     */
    bool getProfile(const std::string& name, Profile& profile) const;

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