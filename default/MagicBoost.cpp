#include "MagicBoost.h"
#include "BoostSession.h"
#include <MagicBoostManager.h> // Use the new manager library
#include <memory>
#include <mutex>
#include <map>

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

MagicBoost::MagicBoost() : mManager(std::make_unique<::rockchip::power::MagicBoostManager>()) {
    mManager->setDebug(false);
}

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

ndk::ScopedAStatus MagicBoost::setThreadAffinity(int32_t in_tid, int32_t in_cpuMask) {
    LOG(INFO) << "MagicBoost::setThreadAffinity";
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
            pair.second->dump(session_dump);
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