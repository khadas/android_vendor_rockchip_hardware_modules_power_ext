#ifndef VENDOR_ROCKCHIP_HARDWARE_INTERFACES_POWER_MAGICBOOST_MANAGER_H
#define VENDOR_ROCKCHIP_HARDWARE_INTERFACES_POWER_MAGICBOOST_MANAGER_H

#include <string>
#include <vector>
#include <map>
#include <thread>
#include <mutex>
#include <chrono>
#include <condition_variable>
#include <json/json.h>
#include <set>

#define LOG_TAG "MagicBoostAIDL"

namespace rockchip {
namespace power {

// Forward declarations
class MagicBoostManager;
class Profile;

/**
 * @struct LockState
 * @brief Holds the state of a resource lock within a cluster.
 */
struct LockState {
    // A sorted container of release times for all active timed locks.
    std::multiset<std::chrono::steady_clock::time_point> timedReleasePoints;
    // Count of indefinite locks (duration 0).
    int indefiniteRefCount = 0;
    // The original value of the resource, to be restored on final release.
    std::string originalValue;
};

// Free functions for file I/O
bool readValueFromFile(const std::string& path, std::string& value);
bool readValueFromFile(const std::string& path, long& value);
bool writeValueToFile(const std::string& path, const std::string& value);

/**
 * @class Cluster
 * @brief Holds information and state for a hardware cluster.
 */
class Cluster {
public:
    Cluster() = default;
    Cluster(const Cluster&) = delete;
    Cluster& operator=(const Cluster&) = delete;
    Cluster(Cluster&&) = delete;
    Cluster& operator=(Cluster&&) = delete;
    
    const std::string& getName() const { return mName; }
    const std::string& getType() const { return mType; }
    const std::string& getBasePath() const { return mBasePath; }
    const std::map<std::string, std::string>& getPaths() const { return mPaths; }
    long getMinFreq() const { return mMinFreq; }
    long getMaxFreq() const { return mMaxFreq; }
    const std::vector<int>& getRelatedCpus() const { return mRelatedCpus; }
    int getLevel() const { return mLevel; }

    std::string toString() const;

    // New methods for resource control
    void acquire(const std::string& pathAlias, const std::string& value, int durationMs, const std::string& profileName, bool debug);
    void release(const std::string& pathAlias, const std::string& profileName, bool debug);

private:
    friend class MagicBoostManager;
    MagicBoostManager* mManager = nullptr; // Back-reference to the manager
    std::string mName;
    std::string mType;
    std::string mBasePath;
    std::string mSwitchPath;
    std::string mSwitchValue;
    std::map<std::string, std::string> mPaths;
    long mMinFreq = -1;
    long mMaxFreq = -1;
    int mLevel = -1;
    std::vector<int> mRelatedCpus;
    
    // We also need initial governor
    std::string mInitialGovernor;

    std::mutex mMutex;
    // Map of path -> LockState for active locks
    std::map<std::string, LockState> mActiveLocks;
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
    friend class MagicBoostManager;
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

    // New methods for profile activation
    void acquire(int durationMs);
    void release();

private:
    void acquire(int durationMs, const std::string& rootProfileName);
    void release(const std::string& rootProfileName);

    friend class MagicBoostManager;
    MagicBoostManager* mManager = nullptr; // Back-reference to the manager
    std::string mName;
    std::string mDescription;
    std::vector<Node> mNodes;
    std::vector<std::string> mAlias;
};

/**
 * @class MagicBoostManager
 * @brief Parses configurations and manages hardware performance states.
 */
class MagicBoostManager {
public:
    explicit MagicBoostManager(const std::string& configPath = "/vendor/etc/magic_boost.json");
    ~MagicBoostManager();

    /**
     * @brief Loads a configuration file.
     * @param configPath The path to the configuration file.
     */
    void loadConfig(const std::string& configPath);

    std::vector<std::string> getAvailableProfiles();
    bool isProfileSupport(const std::string& profileName);

    /**
     * @brief Enables tracing of indefinite profile locks.
     */
    void startTrace();

    /**
     * @brief Disables tracing and clears all trace data.
     */
    void stopTrace();

    /**
     * @brief Enables or disables detailed debug logging.
     * @param enabled True to enable, false to disable.
     */
    void setDebug(bool enabled) { mDebugEnabled = enabled; }
    bool isDebugEnabled() const { return mDebugEnabled; }

    /**
     * @brief Gets all discovered hardware clusters.
     * @return A const reference to the vector of unique_ptrs to clusters.
     */
    const std::vector<std::unique_ptr<Cluster>>& getClusters() const { return mClusters; }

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
    bool getProfile(const std::string& name, Profile& profile);

    // Internal method for profile to find clusters
    void findClustersByAlias(const std::string& alias, const std::string& index, std::vector<Cluster*>& clusters);

    // Public method for profiles to notify the timer thread
    void notifyTimer();

    // Dump state for debugging
    // typeMask: 0x01: Clusters, 0x02: Profiles, 0x04: Traced Profiles
    void dump(std::string& result) {
        dump(result, 0x07);
    }
    void dump(std::string& result, int32_t typeMask);

    /**
     * @brief Enables or disables the entire MagicBoostManager.
     * When disabled, all active locks are released, and new requests are ignored.
     * @param enabled True to enable, false to disable.
     */
    void setEnabled(bool enabled);

    /**
     * @brief Checks if the MagicBoostManager is currently enabled.
     * @return True if enabled, false otherwise.
     */
    bool isEnabled() const;

private:
    friend class Cluster; // Allow Cluster to access private members for tracing

    void parseHardwareInfo(const Json::Value& hardwareInfo);
    void parseProfiles(const Json::Value& profiles);
    void discoverClusters(const Json::Value& hwInfo);
    void sortAndLevelClusters();

    // Note: File I/O functions are now free functions outside the class

    // Timer thread management
    void timerLoop();
    std::thread mTimerThread;
    std::mutex mTimerMutex;
    std::condition_variable mCondition;
    bool mStopTimer = false;
    std::chrono::steady_clock::time_point mNextWakeup;

    std::mutex mEnableMutex;
    bool mEnabled = false;

    std::vector<std::unique_ptr<Cluster>> mClusters;
    std::map<std::string, Profile> mProfiles;
    bool mInitialized = false;
    bool mDebugEnabled = false;

    // Tracing members
    bool mIsTracing = false;
    std::mutex mTraceMutex;
    // Maps a resource path to a set of profile names holding indefinite locks.
    std::map<std::string, std::multiset<std::string>> mTracedProfiles;
};

} // namespace power
} // namespace rockchip

#endif // VENDOR_ROCKCHIP_HARDWARE_INTERFACES_POWER_MAGICBOOST_MANAGER_H 
