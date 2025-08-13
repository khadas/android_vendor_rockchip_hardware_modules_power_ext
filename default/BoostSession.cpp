#include "BoostSession.h"
#include "MagicBoost.h"
#include <android-base/logging.h>
#include <algorithm>
#include <android/binder_ibinder.h>
#include <sstream>

namespace aidl {
namespace rockchip {
namespace hardware {
namespace power {
namespace implementation {

BoostSession::BoostSession(MagicBoost* service, const BoostSessionTag& tag) 
    : mService(service), mTag(tag), 
      mDeathRecipient(AIBinder_DeathRecipient_new(&BoostSession::binderDiedCallback)) {}

BoostSession::~BoostSession() {
    close();
    AIBinder_unlinkToDeath(asBinder().get(), mDeathRecipient.get(), this);
}

void BoostSession::linkToDeath() {
    AIBinder_linkToDeath(asBinder().get(), mDeathRecipient.get(), this);
}

void BoostSession::binderDiedCallback(void* cookie) {
    static_cast<BoostSession*>(cookie)->onDied();
}

void BoostSession::onDied() {
    LOG(INFO) << "BoostSession(pid=" << mTag.pid << ", tag=" << mTag.tag << ") died.";
    // The close() method will release all profiles.
    // The service needs to remove us from its map.
    mService->removeSession(asBinder().get());
}

ndk::ScopedAStatus BoostSession::acquire(const std::string& in_profileName, int32_t in_hintDurationMs) {
    std::lock_guard<std::mutex> lock(mMutex);
    LOG(INFO) << "BoostSession(pid=" << mTag.pid << ", ...)::acquire " << in_profileName;
    
    auto* manager = mService->getManager();
    if (!manager) {
        return ndk::ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
    }

    // Check if profile is already acquired in this session
    auto it = std::find_if(mAcquiredProfiles.begin(), mAcquiredProfiles.end(),
                           [&](const auto& p){ return p.getName() == in_profileName; });
    
    if (it != mAcquiredProfiles.end()) {
        // Profile already acquired, just re-acquire to extend duration
        it->acquire(in_hintDurationMs);
    } else {
        // New profile for this session
        ::rockchip::power::Profile profile;
        if (manager->getProfile(in_profileName, profile)) {
            profile.acquire(in_hintDurationMs);
            mAcquiredProfiles.push_back(profile);
        } else {
            return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_ARGUMENT);
        }
    }
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus BoostSession::release(const std::string& in_profileName) {
    std::lock_guard<std::mutex> lock(mMutex);
    LOG(INFO) << "BoostSession(pid=" << mTag.pid << ", tid=" << mTag.tid << ", tag=" << mTag.tag << ")::release " << in_profileName;
    auto* manager = mService->getManager();
    if (!manager) return ndk::ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);

    auto it = std::find_if(mAcquiredProfiles.begin(), mAcquiredProfiles.end(),
                           [&](const auto& p){ return p.getName() == in_profileName; });

    if (it != mAcquiredProfiles.end()) {
        it->release();
        mAcquiredProfiles.erase(it);
    }
    
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus BoostSession::close() {
    std::lock_guard<std::mutex> lock(mMutex);
    LOG(INFO) << "BoostSession(pid=" << mTag.pid << ", tag=" << mTag.tag << ")::close";
    auto* manager = mService->getManager();
    if (!manager) return ndk::ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);

    for (auto& profile : mAcquiredProfiles) {
        profile.release();
    }
    mAcquiredProfiles.clear();
    return ndk::ScopedAStatus::ok();
}

void BoostSession::dumpSession(std::string& result) {
    std::stringstream ss;
    ss << "  Session (PID=" << mTag.pid << ", TID=" << mTag.tid << ", Tag='" << mTag.tag << "'):" << std::endl;
    
    std::lock_guard<std::mutex> lock(mMutex);
    if (mAcquiredProfiles.empty()) {
        ss << "    - No profiles currently acquired." << std::endl;
    } else {
        ss << "    [Acquired Profiles]:" << std::endl;
        for (const auto& profile : mAcquiredProfiles) {
            ss << "      - " << profile.getName() << std::endl;
        }
    }
    result = ss.str();
}

}  // namespace implementation
}  // namespace power
}  // namespace hardware
}  // namespace rockchip
}  // namespace aidl 
