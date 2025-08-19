#include "include/MagicBoostManager.h"
#include <fstream>
#include <sstream>
#include <dirent.h>

#include <android-base/logging.h>
#include <android-base/file.h>
#include <algorithm>
#include <cerrno>  // For errno
#include <cstdlib> // For strtol

namespace rockchip {
namespace power {

// Free function implementations for file I/O
bool readValueFromFile(const std::string& path, std::string& value) {
     if (android::base::ReadFileToString(path, &value)) {
        if (!value.empty() && value.back() == '\n') {
            value.pop_back();
        }
        return true;
    }
    PLOG(WARNING) << "Failed to read value from: " << path;
    return false;
}

bool readValueFromFile(const std::string& path, long& value) {
    std::string content;
    if (!android::base::ReadFileToString(path, &content)) {
        PLOG(WARNING) << "Failed to read file: " << path;
        return false;
    }

    // Trim trailing whitespace
    size_t last = content.find_last_not_of(" \t\n\r");
    if (last == std::string::npos) {
        LOG(WARNING) << "File contains only whitespace: " << path;
        return false;
    }
    content.erase(last + 1);

    if (content.empty()) {
        LOG(WARNING) << "File is empty after trim: " << path;
        return false;
    }
    
    char* end;
    errno = 0;
    long result = strtol(content.c_str(), &end, 10);

    // Check if strtol consumed the whole string, something was converted, and no range errors
    if (*end == '\0' && end != content.c_str() && errno != ERANGE) {
        value = result;
        return true;
    }
    
    LOG(WARNING) << "Failed to parse long from content: '" << content << "' in file: " << path;
    return false;
}

bool writeValueToFile(const std::string& path, const std::string& value) {
    return android::base::WriteStringToFile(value, path);
}

// toString implementations
std::string Cluster::toString() const {
    std::stringstream ss;
    if (!mSwitchPath.empty()) {
        auto switchPathIt = mPaths.find("switch_path");
        std::string currentSwitchState = "N/A";
        if (switchPathIt != mPaths.end()) {
            readValueFromFile(switchPathIt->second, currentSwitchState);
        }
        ss << "Cluster(name=" << mName << ", type=" << mType
           << ", switch_path=" << switchPathIt->second << ", switch_value=" << currentSwitchState << ")";
        return ss.str();
    }
    ss << "Cluster(name=" << mName << ", type=" << mType 
       << ", level=" << mLevel << ", info_min=" << mMinFreq << ", info_max=" << mMaxFreq << ", initial_gov=" << mInitialGovernor;

    if (!mRelatedCpus.empty()) {
        ss << ", related_cpus=[";
        for (size_t i = 0; i < mRelatedCpus.size(); ++i) {
            ss << mRelatedCpus[i] << (i == mRelatedCpus.size() - 1 ? "" : ", ");
        }
        ss << "]";
    }

    // Read and append current values for debugging in dumpsys
    std::string currentMin = "N/A", currentMax = "N/A", currentGov = "N/A";
    
    auto minPathIt = mPaths.find("min_path");
    if (minPathIt != mPaths.end()) {
        readValueFromFile(minPathIt->second, currentMin);
    }

    auto maxPathIt = mPaths.find("max_path");
    if (maxPathIt != mPaths.end()) {
        readValueFromFile(maxPathIt->second, currentMax);
    }

    auto govPathIt = mPaths.find("governor_path");
    if (govPathIt != mPaths.end()) {
        readValueFromFile(govPathIt->second, currentGov);
    }

    ss << ", current=[min=" << currentMin << ", max=" << currentMax << ", gov='" << currentGov << "'])";
    
    return ss.str();
}

std::string Node::toString() const {
    std::stringstream ss;
    ss << "Node(name=" << mName << ", alias=" << mAlias << ", index=" << mIndex << ", value=" << mValue << ")";
    return ss.str();
}

std::string Profile::toString() const {
    std::stringstream ss;
    ss << "Profile(name=" << mName << ", description='" << mDescription << "', nodes=" << mNodes.size() << ", alias=" << mAlias.size() << ")";
    return ss.str();
}

// Cluster implementation
void Cluster::acquire(const std::string& pathAlias, const std::string& value, int durationMs, const std::string& profileName, bool debug) {
    if (durationMs < 0) {
        LOG(WARNING) << "Invalid duration: " << durationMs << "ms. Request ignored.";
        return;
    }

    std::lock_guard<std::mutex> lock(mMutex);

    auto it = mPaths.find(pathAlias);
    if (it == mPaths.end()) {
        LOG(WARNING) << "Path alias '" << pathAlias << "' not found in cluster " << mName;
        return;
    }
    const std::string& path = it->second;

    // Get or create the lock state
    auto& lockState = mActiveLocks[path];

    // If this is the first acquire of any kind, store the original value
    if (lockState.indefiniteRefCount == 0 && lockState.timedReleasePoints.empty()) {
        if (pathAlias == "min_path") lockState.originalValue = std::to_string(mMinFreq);
        else if (pathAlias == "max_path") lockState.originalValue = std::to_string(mMaxFreq);
        else if (pathAlias == "governor_path") lockState.originalValue = mInitialGovernor;
        else if (pathAlias == "switch_path") lockState.originalValue = mSwitchValue;
        else lockState.originalValue = ""; // No known fallback
    }

    if (durationMs > 0) {
        // Timed lock: add a specific release time point
        auto releaseTime = std::chrono::steady_clock::now() + std::chrono::milliseconds(std::max(durationMs, 500));
        lockState.timedReleasePoints.insert(releaseTime);
        if (debug) {
            LOG(INFO) << "[DEBUG] Acquired timed lock for " << path << " for " << durationMs << "ms. Total timed locks: " << lockState.timedReleasePoints.size();
        }
    } else {
        // Indefinite lock: increment a counter
        lockState.indefiniteRefCount++;
        if (mManager && mManager->mIsTracing) {
            std::lock_guard<std::mutex> traceLock(mManager->mTraceMutex);
            mManager->mTracedProfiles[path].insert(profileName);
        }
        if (debug) {
            LOG(INFO) << "[DEBUG] Acquired indefinite lock for " << path << " by profile " << profileName << ". New refCount: " << lockState.indefiniteRefCount;
        }
    }

    // Write the new value. The policy is that any new acquire overwrites the current value.
    std::string finalValue = value;
    if (value == "max") finalValue = std::to_string(mMaxFreq);
    else if (value == "min") finalValue = std::to_string(mMinFreq);

    if (debug) {
        LOG(INFO) << "[DEBUG] Setting " << path << " to '" << finalValue << "'";
    }

    if (!writeValueToFile(path, finalValue)) {
        LOG(ERROR) << "Failed to write value '" << finalValue << "' to " << path;
    }
}

void Cluster::release(const std::string& pathAlias, const std::string& profileName, bool debug) {
    std::lock_guard<std::mutex> lock(mMutex);

    auto pathIt = mPaths.find(pathAlias);
    if (pathIt == mPaths.end()) return;
    const std::string& path = pathIt->second;

    auto lockIt = mActiveLocks.find(path);
    if (lockIt == mActiveLocks.end()) {
        if (debug) {
            LOG(WARNING) << "Attempted to release a lock that was not active for path: " << path;
        }
        return;
    }

    auto& lockState = lockIt->second;

    // Prioritize releasing an indefinite lock
    if (lockState.indefiniteRefCount > 0) {
        lockState.indefiniteRefCount--;
        if (mManager && mManager->mIsTracing) {
            std::lock_guard<std::mutex> traceLock(mManager->mTraceMutex);
            auto it = mManager->mTracedProfiles[path].find(profileName);
            if (it != mManager->mTracedProfiles[path].end()) {
                mManager->mTracedProfiles[path].erase(it);
            }
        }
        if (debug) {
            LOG(INFO) << "[DEBUG] Released indefinite lock for " << path << " by profile " << profileName << ". New refCount: " << lockState.indefiniteRefCount;
        }
    }
    // Otherwise, release a timed lock
    else if (!lockState.timedReleasePoints.empty()) {
        // Remove the timed lock that would expire last.
        auto it_to_erase = --lockState.timedReleasePoints.end();
        lockState.timedReleasePoints.erase(it_to_erase);
        if (debug) {
            LOG(INFO) << "[DEBUG] Released timed lock for " << path << ". Remaining timed locks: " << lockState.timedReleasePoints.size();
        }
    }
    // No locks to release
    else {
        LOG(WARNING) << "Attempted to release a lock for " << path << ", but no active indefinite or timed locks found.";
        return; // Nothing to do
    }

    // If this was the last lock of any kind, restore the original value
    if (lockState.indefiniteRefCount == 0 && lockState.timedReleasePoints.empty()) {
        if (!lockState.originalValue.empty()) {
            if (debug) {
                LOG(INFO) << "[DEBUG] Last lock released. Restoring " << path
                          << " to original value '" << lockState.originalValue << "'";
            }
            writeValueToFile(path, lockState.originalValue);
        }
        mActiveLocks.erase(lockIt);
    }
}

// Profile implementation
void Profile::acquire(int durationMs) {
    // This is the public entry point. The root profile is this profile itself.
    acquire(durationMs, getName());
}

void Profile::release() {
    // This is the public entry point. The root profile is this profile itself.
    release(getName());
}

void Profile::acquire(int durationMs, const std::string& rootProfileName) {
    if (!mManager) return;

    if (mManager->isDebugEnabled()) {
        LOG(INFO) << "[DEBUG] Acquiring profile '" << getName() << "' for " << durationMs << "ms (Root: " << rootProfileName << ")";
    }

    if (!mManager->isEnabled()) {
        if (mManager->isDebugEnabled()) {
            LOG(WARNING) << "MagicBoostManager is disabled. Ignoring acquire request for profile '" << getName() << "'.";
        }
        return;
    }
    
    // Handle alias profiles, passing the root profile name down the chain
    for (const auto& aliasName : mAlias) {
        Profile aliasedProfile;
        if (mManager->getProfile(aliasName, aliasedProfile)) {
            aliasedProfile.acquire(durationMs, rootProfileName);
        }
    }

    // Handle nodes
    for (const auto& node : mNodes) {
        std::vector<Cluster*> targetClusters;
        mManager->findClustersByAlias(node.getAlias(), node.getIndex(), targetClusters);
        for (Cluster* cluster : targetClusters) {
            for (const auto& pathAlias : node.getPathAlias()) {
                cluster->acquire(pathAlias, node.getValue(), durationMs, rootProfileName, mManager->isDebugEnabled());
            }
        }
    }

    // After successfully acquiring, notify the timer thread to re-evaluate wakeup time
    mManager->notifyTimer();
}

void Profile::release(const std::string& rootProfileName) {
    if (!mManager) return;

    if (mManager->isDebugEnabled()) {
        LOG(INFO) << "[DEBUG] Releasing profile '" << getName() << "' (Root: " << rootProfileName << ")";
    }

    if (!mManager->isEnabled()) {
        if (mManager->isDebugEnabled()) {
            LOG(WARNING) << "MagicBoostManager is disabled. Ignoring release request for profile '" << getName() << "'.";
        }
        return;
    }

    for (const auto& aliasName : mAlias) {
        Profile aliasedProfile;
        if (mManager->getProfile(aliasName, aliasedProfile)) {
            aliasedProfile.release(rootProfileName);
        }
    }

    for (const auto& node : mNodes) {
        std::vector<Cluster*> targetClusters;
        mManager->findClustersByAlias(node.getAlias(), node.getIndex(), targetClusters);
        for (Cluster* cluster : targetClusters) {
            for (const auto& pathAlias : node.getPathAlias()) {
                cluster->release(pathAlias, rootProfileName, mManager->isDebugEnabled());
            }
        }
    }
}

// MagicBoostManager implementation
MagicBoostManager::MagicBoostManager(const std::string& configPath) {
    loadConfig(configPath);
    mTimerThread = std::thread(&MagicBoostManager::timerLoop, this);
}

MagicBoostManager::~MagicBoostManager() {
    {
        std::lock_guard<std::mutex> lock(mTimerMutex);
        mStopTimer = true;
    }
    mCondition.notify_one();
    if (mTimerThread.joinable()) {
        mTimerThread.join();
    }
}

void MagicBoostManager::loadConfig(const std::string& configPath) {
    std::ifstream configFile(configPath);
    if (!configFile.is_open()) {
        LOG(ERROR) << "Failed to open config file: " << configPath;
        return;
    }

    Json::Value root;
    Json::Reader reader;
    if (!reader.parse(configFile, root)) {
        LOG(ERROR) << "Failed to parse config file: " << configPath;
        return;
    }

    if (root.isMember("hardware_info") && root["hardware_info"].isArray()) {
        parseHardwareInfo(root["hardware_info"]);
        // Sort clusters by name for predictable indexing
        std::sort(mClusters.begin(), mClusters.end(), [](const auto& a, const auto& b){
            return a->getName() < b->getName();
        });
    }

    sortAndLevelClusters();

    if (root.isMember("profiles") && root["profiles"].isArray()) {
        parseProfiles(root["profiles"]);
    }
    
    mInitialized = !mClusters.empty() && !mProfiles.empty();
    if (mInitialized) {
        LOG(INFO) << "loading config file: " << configPath << " successfully.";
    } else {
        LOG(ERROR) << "MagicBoostConfig initialization failed. Check config file and system state.";
    }
}

void MagicBoostManager::parseHardwareInfo(const Json::Value& hardwareInfo) {
    for (const auto& hwInfo : hardwareInfo) {
        discoverClusters(hwInfo);
    }
}

void MagicBoostManager::discoverClusters(const Json::Value& hwInfo) {
    std::string basePath = hwInfo.get("base_path", "").asString();
    std::string parser = hwInfo.get("parser", "").asString();
    std::string typeName = hwInfo.get("name", "").asString();

    if (basePath.empty() || parser.empty() || typeName.empty()) {
        LOG(WARNING) << "Skipping invalid hardware_info entry.";
        return;
    }

    DIR* dir = opendir(basePath.c_str());
    if (!dir) {
        PLOG(ERROR) << "Failed to open base path: " << basePath;
        return;
    }

    struct dirent* entry;
    while ((entry = readdir(dir)) != nullptr) {
        if (entry->d_type == DT_DIR || entry->d_type == DT_LNK) {
            std::string dirName(entry->d_name);
            if (dirName.find(parser) != std::string::npos) {
                auto cluster = std::make_unique<Cluster>();
                cluster->mManager = this; // Set back-reference
                cluster->mName = dirName;
                cluster->mType = typeName;
                cluster->mBasePath = basePath + "/" + dirName;

                // 动态填充路径
                for (auto const& id : hwInfo.getMemberNames()) {
                    if (id.find("_path") != std::string::npos) {
                        cluster->mPaths[id] = cluster->mBasePath + "/" + hwInfo[id].asString();
                    }
                }
                
                // 读取频率信息
                if(hwInfo.isMember("info_min_path")) {
                     readValueFromFile(cluster->mPaths["info_min_path"], cluster->mMinFreq);
                }
                if(hwInfo.isMember("info_max_path")) {
                     readValueFromFile(cluster->mPaths["info_max_path"], cluster->mMaxFreq);
                }

                // Read related cpus if sub_path is defined
                if (hwInfo.isMember("sub_path")) {
                    std::string relatedCpusStr;
                    if (readValueFromFile(cluster->mPaths["sub_path"], relatedCpusStr)) {
                        std::istringstream iss(relatedCpusStr);
                        int cpu_id;
                        while (iss >> cpu_id) {  // 自动以空白字符分隔
                            if (cpu_id >= 0) {
                                cluster->mRelatedCpus.push_back(cpu_id);
                            } else {
                                LOG(WARNING) << "Invalid CPU id: " << cpu_id;
                            }
                        }
                    }
                }

                // Also read the initial governor state
                if (hwInfo.isMember("governor_path")) {
                    // Set a default governor on initialization if specified
                    if (hwInfo.isMember("default_gov")) {
                        std::string defaultGov = hwInfo["default_gov"].asString();
                        cluster->mInitialGovernor = defaultGov;
                    } else {
                        // Read back the (potentially new) governor as the initial state
                        readValueFromFile(cluster->mPaths["governor_path"], cluster->mInitialGovernor);
                    }
                }

                if (hwInfo.isMember("switch_path")) {
                    cluster->mSwitchPath = cluster->mBasePath + "/" + hwInfo["switch_path"].asString();
                    if (access(cluster->mSwitchPath.c_str(), F_OK) != 0) {
                        LOG(WARNING) << "Switch path " << cluster->mSwitchPath << " does not exist.";
                        cluster->mSwitchPath = "";
                        continue;
                    }
                    readValueFromFile(cluster->mSwitchPath, cluster->mSwitchValue);
                }

                mClusters.push_back(std::move(cluster));
                LOG(INFO) << "Discovered " << mClusters.back()->toString();
            }
        }
    }
    closedir(dir);
}

void MagicBoostManager::sortAndLevelClusters() {
    if (mClusters.empty()) return;

    // Group clusters by type
    std::map<std::string, std::vector<Cluster*>> typedClusters;
    for (auto& cluster_ptr : mClusters) {
        typedClusters[cluster_ptr->getType()].push_back(cluster_ptr.get());
    }

    // Sort and level within each type group
    for (auto& pair : typedClusters) {
        auto& clusters = pair.second;
        // Sort by max_freq in ascending order
        std::sort(clusters.begin(), clusters.end(), [](const Cluster* a, const Cluster* b) {
            return a->getMaxFreq() < b->getMaxFreq();
        });

        // Assign levels
        if (!clusters.empty()) {
            int currentLevel = 1;
            clusters[0]->mLevel = currentLevel;
            for (size_t i = 1; i < clusters.size(); ++i) {
                if (clusters[i]->getMaxFreq() > clusters[i-1]->getMaxFreq()) {
                    currentLevel++;
                }
                clusters[i]->mLevel = currentLevel;
            }
        }
    }
}

void MagicBoostManager::parseProfiles(const Json::Value& profiles) {
    for (const auto& profileJson : profiles) {
        Profile p;
        p.mManager = this; // Set back-reference
        p.mName = profileJson.get("name", "unnamed").asString();
        p.mDescription = profileJson.get("description", "").asString();
        
        if (profileJson.isMember("nodes") && profileJson["nodes"].isArray()) {
            for (const auto& nodeJson : profileJson["nodes"]) {
                Node node;
                node.mName = nodeJson.get("name", "").asString();
                node.mAlias = nodeJson.get("alias", "").asString();
                node.mIndex = nodeJson.get("index", "all").asString();
                node.mValue = nodeJson.get("value", "").asString();
                if (nodeJson.isMember("path_alias") && nodeJson["path_alias"].isArray()) {
                    for (const auto& pa : nodeJson["path_alias"]) {
                        node.mPathAlias.push_back(pa.asString());
                    }
                }
                p.mNodes.push_back(node);
            }
        }

        if (profileJson.isMember("alias") && profileJson["alias"].isArray()) {
            for (const auto& aliasName : profileJson["alias"]) {
                p.mAlias.push_back(aliasName.asString());
            }
        }
        
        // 如果profile同名，会覆盖上一个（这是map的默认行为）
        mProfiles[p.getName()] = p;
    }
}

void MagicBoostManager::findClustersByAlias(const std::string& alias, const std::string& indexStr, std::vector<Cluster*>& clusters) {
    // Collect all clusters of the requested type first.
    // This is important because indices are relative to the type, not the global list.
    std::vector<Cluster*> typedClusters;
    for (auto& cluster_ptr : mClusters) {
        if (cluster_ptr->getType() == alias) {
            typedClusters.push_back(cluster_ptr.get());
        }
    }

    if (indexStr == "all") {
        clusters.insert(clusters.end(), typedClusters.begin(), typedClusters.end());
        return;
    }

    // Handle numeric index
    char* end;
    errno = 0;
    long idx = strtol(indexStr.c_str(), &end, 10);

    // Check for conversion errors
    if (end == indexStr.c_str() || *end != '\0' || errno == ERANGE) {
        LOG(WARNING) << "Invalid numeric index in profile node: '" << indexStr << "'";
        return;
    }

    if (idx >= 0 && static_cast<size_t>(idx) < typedClusters.size()) {
        clusters.push_back(typedClusters[idx]);
    } else {
        LOG(WARNING) << "Index " << idx << " is out of bounds for alias '" << alias
                     << "' which has " << typedClusters.size() << " clusters.";
    }
}

bool MagicBoostManager::getProfile(const std::string& name, Profile& profile) {
    if (!mInitialized) return false;
    auto it = mProfiles.find(name);
    if (it != mProfiles.end()) {
        profile = it->second;
        profile.mManager = this; // Ensure manager is set
        return true;
    }
    return false;
}

bool MagicBoostManager::isProfileSupport(const std::string& profileName) {
    if (!mInitialized) return false;
    return mProfiles.count(profileName) > 0;
}

void MagicBoostManager::notifyTimer() {
    std::lock_guard<std::mutex> lock(mTimerMutex);
    mCondition.notify_one();
}

void MagicBoostManager::timerLoop() {
    std::unique_lock<std::mutex> lock(mTimerMutex);
    while (true) {
        mNextWakeup = std::chrono::steady_clock::time_point::max();
        auto now = std::chrono::steady_clock::now();

        for (auto& cluster_ptr : mClusters) {
            std::vector<std::pair<std::string, std::string>> pathsToRestore;

            {
                std::lock_guard<std::mutex> clusterLock(cluster_ptr->mMutex);
                for (auto lockIt = cluster_ptr->mActiveLocks.begin(); lockIt != cluster_ptr->mActiveLocks.end(); ) {
                    auto& lockState = lockIt->second;

                    // Erase all expired time points from the multiset
                    lockState.timedReleasePoints.erase(
                        lockState.timedReleasePoints.begin(),
                        lockState.timedReleasePoints.upper_bound(now)
                    );

                    // If this was the last lock of any kind, schedule restoration
                    if (lockState.indefiniteRefCount == 0 && lockState.timedReleasePoints.empty()) {
                        pathsToRestore.emplace_back(lockIt->first, lockState.originalValue);
                        lockIt = cluster_ptr->mActiveLocks.erase(lockIt);
                        continue; // Continue to the next active lock
                    }

                    // If there are remaining timed locks, find the next wakeup time
                    if (!lockState.timedReleasePoints.empty()) {
                        auto next_in_set = *lockState.timedReleasePoints.begin();
                        if (next_in_set < mNextWakeup) {
                            mNextWakeup = next_in_set;
                        }
                    }
                    ++lockIt;
                }
            } // Cluster lock is released here.

            // 2. Perform slow file I/O outside the lock to minimize contention.
            if (!pathsToRestore.empty()) {
                for (const auto& pair : pathsToRestore) {
                     if (mDebugEnabled) {
                        LOG(INFO) << "[DEBUG] All locks expired/released. Restoring " << pair.first
                                  << " to initial value '" << pair.second << "'";
                    }
                    writeValueToFile(pair.first, pair.second);
                }
            }
        }

        // Check the stop condition before waiting
        if (mStopTimer) {
            break;
        }

        if (mNextWakeup != std::chrono::steady_clock::time_point::max()) {
            mCondition.wait_until(lock, mNextWakeup);
        } else {
            mCondition.wait(lock);
        }
    }
}

std::vector<std::string> MagicBoostManager::getAvailableProfiles() {
    std::vector<std::string> profileNames;
    if (!mInitialized) return profileNames;

    for (const auto& pair : mProfiles) {
        profileNames.push_back(pair.first);
    }
    return profileNames;
}

void MagicBoostManager::dump(std::string& result, int32_t typeMask) {
    std::stringstream ss;
    ss << "---------- MagicBoost Manager State ----------" << std::endl;
    
    ss << "\n[Initialized]: " << (mInitialized ? "Yes" : "No") << std::endl;
    ss << "[Enabled]: " << (mEnabled ? "Yes" : "No") << std::endl;
    ss << "[Debug Mode]: " << (mDebugEnabled ? "On" : "Off") << std::endl;
    ss << "[Trace Mode]: " << (mIsTracing ? "On" : "Off") << std::endl;

    if (typeMask & 0x01) {
        ss << "\n---------- Discovered Clusters (" << mClusters.size() << ") ----------" << std::endl;
        for (const auto& cluster_ptr : mClusters) {
            ss << "  - " << cluster_ptr->toString() << std::endl;
            std::lock_guard<std::mutex> lock(cluster_ptr->mMutex);
            if (!cluster_ptr->mActiveLocks.empty()) {
                ss << "    [Active Locks]:" << std::endl;
                for (const auto& lock_pair : cluster_ptr->mActiveLocks) {
                    const std::string& path = lock_pair.first;
                    const auto& lockState = lock_pair.second;
                    
                    ss << "      - Path: " << path << std::endl;
                    ss << "        Original Value: '" << lockState.originalValue << "'" << std::endl;
                    ss << "        Indefinite Locks: " << lockState.indefiniteRefCount << std::endl;
                    ss << "        Timed Locks: " << lockState.timedReleasePoints.size() << std::endl;

                    if (!lockState.timedReleasePoints.empty()) {
                        auto next_expiry = *lockState.timedReleasePoints.begin();
                        auto time_left_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                            next_expiry - std::chrono::steady_clock::now()
                        ).count();
                        ss << "        Next Timed Release (ms): " << (time_left_ms > 0 ? std::to_string(time_left_ms) : "0") << std::endl;
                    }
                }
            }
        }
    }

    if (typeMask & 0x04) {
        std::lock_guard<std::mutex> lock(mTraceMutex);
        ss << "\n---------- Active Indefinite Traces (" << mTracedProfiles.size() << ") ----------" << std::endl;
        if (mTracedProfiles.empty()) {
            ss << "  No active indefinite locks being traced." << std::endl;
        } else {
            for (const auto& trace_pair : mTracedProfiles) {
                const std::string& path = trace_pair.first;
                const auto& profiles = trace_pair.second;
                if (profiles.empty()) continue;

                ss << "  - Path: " << path << std::endl;
                ss << "    Profiles: ";
                std::string profile_list;
                for (const auto& profile_name : profiles) {
                    profile_list += "'" + profile_name + "', ";
                }
                // Remove trailing comma and space
                if (!profile_list.empty()) {
                    profile_list.pop_back();
                    profile_list.pop_back();
                }
                ss << profile_list << std::endl;
            }
        }
    }

    if (typeMask & 0x02) {
        ss << "\n---------- Available Profiles (" << mProfiles.size() << ") ----------" << std::endl;
        for (const auto& pair : mProfiles) {
            ss << "  - " << pair.second.toString() << std::endl;
        }
    }

    result += ss.str();
}

void MagicBoostManager::startTrace() {
    std::lock_guard<std::mutex> lock(mTraceMutex);
    mIsTracing = true;
    mTracedProfiles.clear();
    LOG(INFO) << "MagicBoost trace started.";
}

void MagicBoostManager::stopTrace() {
    std::lock_guard<std::mutex> lock(mTraceMutex);
    mIsTracing = false;
    mTracedProfiles.clear();
    LOG(INFO) << "MagicBoost trace stopped.";
}

void MagicBoostManager::setEnabled(bool enabled) {
    std::lock_guard<std::mutex> lock(mEnableMutex);
    if (mEnabled == enabled) return;

    mEnabled = enabled;

    if (!enabled) {
        LOG(INFO) << "Disabling MagicBoostManager. Releasing all active locks.";
        // Release all active locks and restore initial state
        for (auto& cluster_ptr : mClusters) {
            std::lock_guard<std::mutex> clusterLock(cluster_ptr->mMutex);
            for (auto it = cluster_ptr->mActiveLocks.begin(); it != cluster_ptr->mActiveLocks.end(); ) {
                if (!it->second.originalValue.empty()) {
                    writeValueToFile(it->first, it->second.originalValue);
                }
                it = cluster_ptr->mActiveLocks.erase(it);
            }
        }
        // Notify the timer thread to re-evaluate its wait condition
        notifyTimer();
    } else {
        LOG(INFO) << "Enabling MagicBoostManager.";
    }
}

bool MagicBoostManager::isEnabled() const {
    // No lock needed for const read of atomic/bool if atomicity is not strictly required with other state changes.
    // However, to be safe against instruction reordering by the compiler or CPU, a lock is better.
    // But for this specific use case, a simple return is likely fine. Let's stick with simplicity.
    return mEnabled;
}

} // namespace power
} // namespace rockchip