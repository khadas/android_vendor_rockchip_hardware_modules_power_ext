#include "MagicBoost.h"
#include "BoostSession.h"
#include <MagicBoostManager.h> // Use the new manager library
#include <memory>
#include <mutex>
#include <map>
#include <sched.h>

#include <android-base/logging.h>
#include <android/binder_ibinder.h> // For AIBinder_getCallingPid
#include <utils/String16.h>
#include <utils/Trace.h>

namespace aidl {
namespace rockchip {
namespace hardware {
namespace power {
namespace implementation {

// --- MagicBoost implementation ---

MagicBoost::MagicBoost(::rockchip::power::MagicBoostManager* manager) : mManager(manager) {}

MagicBoost::~MagicBoost() {}

void MagicBoost::removeSession(const AIBinder* who) {
    std::lock_guard<std::mutex> lock(mSessionMutex);
    LOG(INFO) << "Removing dead session for binder: " << who;
    mSessions.erase(const_cast<AIBinder*>(who));
}

ndk::ScopedAStatus MagicBoost::openSession(const BoostSessionTag& in_tag,
                                           std::shared_ptr<IBoostSession>* _aidl_return) {
    const pid_t callingPid = AIBinder_getCallingPid();
    LOG(INFO) << "MagicBoost::openSession for tag (pid=" << in_tag.pid << ", tid=" << in_tag.tid << ", tag=" << in_tag.tag 
              << ") from calling PID: " << callingPid;
    
    // Security checks
    if (in_tag.pid != callingPid) { 
        LOG(ERROR) << "PID mismatch: provided pid=" << in_tag.pid << ", but caller pid=" << callingPid;
        *_aidl_return = nullptr;
        return ndk::ScopedAStatus::fromExceptionCode(EX_SECURITY); 
    }
    if (in_tag.tid <= 0) { 
        LOG(ERROR) << "Invalid BoostSessionTag: tid must be positive.";
        *_aidl_return = nullptr;
        return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_ARGUMENT); 
    }

    auto session = ndk::SharedRefBase::make<BoostSession>(this, in_tag);
    session->linkToDeath();
    
    AIBinder* binder = session->asBinder().get();
    std::lock_guard<std::mutex> lock(mSessionMutex);
    mSessions[binder] = session;

    *_aidl_return = session;
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus MagicBoost::openSessionAsync(const BoostSessionTag& in_tag,
                                                const std::shared_ptr<IBoostSessionCallback>& cb) {
    if (!cb) {
        LOG(ERROR) << "Missing callback";
        return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_ARGUMENT);
    }

    const pid_t callingPid = AIBinder_getCallingPid();
    const uid_t callingUid = AIBinder_getCallingUid();
    LOG(INFO) << "MagicBoost::openSessionAsync for tag (pid=" << in_tag.pid << ", tid="
              << in_tag.tid << ", tag=" << in_tag.tag
              << ") from calling PID: " << callingPid << ", UID: " << callingUid;

    // Skipping check for system_server
    if (callingUid != 1000) {
        // Security checks
        if (in_tag.pid != callingPid) {
            LOG(ERROR) << "PID mismatch: provided pid=" << in_tag.pid << ", but caller pid=" << callingPid;
            cb->onSessionCreated(-1, nullptr);
            return ndk::ScopedAStatus::ok();
        }
        if (in_tag.tid <= 0) {
            LOG(ERROR) << "Invalid BoostSessionTag: tid must be positive.";
            cb->onSessionCreated(-2, nullptr);
            return ndk::ScopedAStatus::ok();
        }
    }

    auto session = ndk::SharedRefBase::make<BoostSession>(this, in_tag);
    session->linkToDeath();

    AIBinder* binder = session->asBinder().get();
    std::lock_guard<std::mutex> lock(mSessionMutex);
    mSessions[binder] = session;

    cb->onSessionCreated(0, session);
    return ndk::ScopedAStatus::ok();
}
ndk::ScopedAStatus MagicBoost::getAvailableProfiles(std::vector<BoostProfile>* _aidl_return) {
    if (mManager) {
        auto profileNames = mManager->getAvailableProfiles();
        for (const auto& name : profileNames) {
            _aidl_return->push_back({.name = name});
        }
    }
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus MagicBoost::isProfileSupported(const std::string& in_profileName, bool* _aidl_return) {
    if (mManager) {
        *_aidl_return = mManager->isProfileSupport(in_profileName);
    } else {
        *_aidl_return = false;
    }
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus MagicBoost::registerBoostConfig(const BoostConfig& in_config) {
    LOG(INFO) << "MagicBoost::registerBoostConfig";
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus MagicBoost::unregisterBoostConfig(const std::string& in_configName) {
    LOG(INFO) << "MagicBoost::unregisterBoostConfig";
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus MagicBoost::boostProcess(int32_t in_pid, int32_t in_durationMs) {
    LOG(INFO) << "MagicBoost::boostProcess";
    return ndk::ScopedAStatus::ok();
}

// 设置线程亲和性
// in_cpuMask 代表需要绑定的核心，大于 0 时按照位图来解析，小于 0 时按照集群等级来解析，等于 0 时清除亲和性
// 位图解析：1<<0 表示绑定第 0 核心，1<<1 表示绑定第 1 核心，1<<2 表示绑定第 2 核心，1<<3 表示绑定第 3 核心
// 例如：in_cpuMask = 0x0A = 0b0000'1010，表示需要绑定第 1、3 核心，其他核心不绑定
// 例如：in_cpuMask = 0x00 = 0b0000'0000，表示不绑定任何核心
// 例如：in_cpuMask = 0x0F = 0b0000'1111，表示绑定 0-3 核心
// 例如：in_cpuMask = 0x03 = 0b0000'0011，表示绑定 0、1 核心
// 集群等级解析：
// 例如：in_cpuMask = 0，表示不绑定任何核心
// in_cpuMask = -1, 绑定所有 level = 1 的核心
// in_cpuMask = -2, 绑定所有 level = 2 的核心
// ...
ndk::ScopedAStatus MagicBoost::setThreadAffinity(int32_t in_tid, int32_t in_cpuMask) {
    if (!mManager) {
        LOG(ERROR) << "MagicBoostManager is not initialized.";
        return ndk::ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
    }

    // First, gather all available CPUs from all cpu-type clusters.
    std::set<int> all_available_cpus;
    const auto& all_clusters = mManager->getClusters();
    for (const auto& cluster_ptr : all_clusters) {
        if (cluster_ptr->getType() == "cpu") {
            const auto& cpus = cluster_ptr->getRelatedCpus();
            all_available_cpus.insert(cpus.begin(), cpus.end());
        }
    }

    cpu_set_t mask;
    CPU_ZERO(&mask);
    std::stringstream cpu_list_ss;

    if (in_cpuMask > 0) {
        // 正值：作为位图处理，并验证核心是否存在
        LOG(INFO) << "Setting affinity for tid " << in_tid << " using bitmask: 0x" << std::hex
                  << in_cpuMask;
        for (int i = 0; i < (sizeof(in_cpuMask) * 8); ++i) {
            if ((in_cpuMask >> i) & 1) {
                if (all_available_cpus.count(i)) {
                    CPU_SET(i, &mask);
                    cpu_list_ss << i << " ";
                } else {
                    LOG(WARNING) << "Requested CPU core " << i << " is not available and will be ignored.";
                }
            }
        }
        if (CPU_COUNT(&mask) == 0) {
            LOG(ERROR) << "None of the CPUs specified in the bitmask are available.";
            return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_ARGUMENT);
        }
    } else if (in_cpuMask < 0) {
        // 负值：作为集群等级处理
        int targetLevel = -in_cpuMask;
        LOG(INFO) << "Setting affinity for tid " << in_tid << " to CPU cluster level: " << targetLevel;
        bool cluster_found = false;
        for (const auto& cluster_ptr : all_clusters) {
            if (cluster_ptr->getType() == "cpu" && cluster_ptr->getLevel() == targetLevel) {
                cluster_found = true;
                const auto& cpus = cluster_ptr->getRelatedCpus();
                for (int cpu : cpus) {
                    if (cpu >= 0) {
                        CPU_SET(cpu, &mask);
                        cpu_list_ss << cpu << " ";
                    }
                }
            }
        }
        if (!cluster_found) {
            LOG(WARNING) << "No CPU cluster found for level: " << targetLevel;
            return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_ARGUMENT);
        }
    } else {  // in_cpuMask == 0
        // 零：清除亲和性（绑定到所有可用核心）
        LOG(INFO) << "Clearing affinity for tid " << in_tid;
        if (all_available_cpus.empty()) {
            LOG(ERROR) << "No available CPU cores found";
            return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_STATE);
        }
        for (int cpu : all_available_cpus) {
            CPU_SET(cpu, &mask);
            cpu_list_ss << cpu << " ";
        }
    }

    if (sched_setaffinity(in_tid, sizeof(cpu_set_t), &mask) == -1) {
        PLOG(ERROR) << "Failed to set thread affinity for tid " << in_tid;
        return ndk::ScopedAStatus::fromServiceSpecificError(errno);
    }

    if (CPU_COUNT(&mask) > 0) {
        LOG(INFO) << "Successfully set affinity for tid " << in_tid << " to cpus: ["
                  << cpu_list_ss.str() << "]";
    } else {
        LOG(WARNING) << "Set affinity for tid " << in_tid
                     << " with an empty CPU mask. The thread may not run.";
    }

    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus MagicBoost::enableBoostGlobal(bool in_enable) {
    LOG(INFO) << "MagicBoost::enableBoostGlobal";
    return ndk::ScopedAStatus::ok();
}

binder_status_t MagicBoost::dump(int fd, const char** args, uint32_t numArgs) {
    std::string result;
    bool debugRequested = false;

    for (uint32_t i = 0; i < numArgs; i++) {
        if (strcmp(args[i], "debug") == 0) {
            debugRequested = true;
            break;
        }
    }

    if (mManager) {
        mManager->setDebug(debugRequested);
        if (debugRequested) {
            result += "Debug mode has been ENABLED.\n\n";
        } else {
            result += "Debug mode has been DISABLED.\n\n";
        }
        mManager->dump(result);
    } else {
        result = "MagicBoostManager is not initialized.\n";
    }

    result += "\n---------- Active Sessions (" + std::to_string(mSessions.size()) + ") ----------\n";
    if (mSessions.empty()) {
        result += "  No active sessions.\n";
    } else {
        std::lock_guard<std::mutex> lock(mSessionMutex);
        for (const auto& pair : mSessions) {
            std::string session_dump;
            pair.second->dumpSession(session_dump);
            result += session_dump;
        }
    }

    // Write the final string to the file descriptor
    write(fd, result.c_str(), result.length());
    return STATUS_OK;
}

}  // namespace implementation
}  // namespace power
}  // namespace hardware
}  // namespace rockchip
}  // namespace aidl 
