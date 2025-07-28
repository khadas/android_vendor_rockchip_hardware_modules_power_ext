#include "include/MagicBoostConfig.h"
#include <fstream>
#include <sstream>
#include <dirent.h>
#include <android-base/logging.h>
#include <android-base/file.h>

namespace rockchip {
namespace power {

// toString implementations
std::string Cluster::toString() const {
    std::stringstream ss;
    ss << "Cluster(name=" << mName << ", type=" << mType << ", minFreq=" << mMinFreq << ", maxFreq=" << mMaxFreq << ")";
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


MagicBoostConfig::MagicBoostConfig(const std::string& configPath) {
    loadConfig(configPath);
}

void MagicBoostConfig::loadConfig(const std::string& configPath) {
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
    }

    if (root.isMember("profiles") && root["profiles"].isArray()) {
        parseProfiles(root["profiles"]);
    }
    
    mInitialized = !mClusters.empty() && !mProfiles.empty();
    if (mInitialized) {
        LOG(INFO) << "MagicBoostConfig initialized successfully.";
    } else {
        LOG(ERROR) << "MagicBoostConfig initialization failed. Check config file and system state.";
    }
}

void MagicBoostConfig::parseHardwareInfo(const Json::Value& hardwareInfo) {
    for (const auto& hwInfo : hardwareInfo) {
        discoverClusters(hwInfo);
    }
}

void MagicBoostConfig::discoverClusters(const Json::Value& hwInfo) {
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
                Cluster cluster;
                cluster.mName = dirName;
                cluster.mType = typeName;
                cluster.mBasePath = basePath + "/" + dirName;

                // 动态填充路径
                for (auto const& id : hwInfo.getMemberNames()) {
                    if (id.find("_path") != std::string::npos) {
                        cluster.mPaths[id] = cluster.mBasePath + "/" + hwInfo[id].asString();
                    }
                }
                
                // 读取频率信息
                if(hwInfo.isMember("info_min_path")) {
                     readValueFromFile(cluster.mPaths["info_min_path"], cluster.mMinFreq);
                }
                if(hwInfo.isMember("info_max_path")) {
                     readValueFromFile(cluster.mPaths["info_max_path"], cluster.mMaxFreq);
                }

                mClusters.push_back(cluster);
                LOG(INFO) << "Discovered " << cluster.toString();
            }
        }
    }
    closedir(dir);
}


void MagicBoostConfig::parseProfiles(const Json::Value& profiles) {
    for (const auto& profileJson : profiles) {
        Profile p;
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
        
        mProfiles[p.getName()] = p;
    }
}


std::vector<std::string> MagicBoostConfig::getAvailableProfiles() {
    std::vector<std::string> profileNames;
    if (!mInitialized) return profileNames;

    for (const auto& pair : mProfiles) {
        profileNames.push_back(pair.first);
    }
    return profileNames;
}

bool MagicBoostConfig::isProfileSupport(const std::string& profileName) {
    if (!mInitialized) return false;
    return mProfiles.count(profileName) > 0;
}

bool MagicBoostConfig::getProfile(const std::string& name, Profile& profile) const {
    if (!mInitialized) return false;
    auto it = mProfiles.find(name);
    if (it != mProfiles.end()) {
        profile = it->second;
        return true;
    }
    return false;
}

bool MagicBoostConfig::readValueFromFile(const std::string& path, long& value) {
    std::string content;
    if (android::base::ReadFileToString(path, &content)) {
        value = std::stol(content);
        return true;
    }
    PLOG(WARNING) << "Failed to read value from: " << path;
    return false;
}

bool MagicBoostConfig::readValueFromFile(const std::string& path, std::string& value) {
     if (android::base::ReadFileToString(path, &value)) {
        // Trim trailing newline
        if (!value.empty() && value.back() == '\n') {
            value.pop_back();
        }
        return true;
    }
    PLOG(WARNING) << "Failed to read value from: " << path;
    return false;
}

} // namespace power
} // namespace rockchip 