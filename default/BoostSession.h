#pragma once

#include <aidl/rockchip/hardware/power/BnBoostSession.h>
#include <aidl/rockchip/hardware/power/BoostSessionTag.h>
#include <android/binder_auto_utils.h>
#include "MagicBoost.h" // Include MagicBoost to get its definition
#include <string>
#include <vector>
#include <mutex>

namespace aidl {
namespace rockchip {
namespace hardware {
namespace power {
namespace implementation {

class MagicBoost; // Forward declaration

class BoostSession : public BnBoostSession {
public:
    explicit BoostSession(MagicBoost* service, const BoostSessionTag& tag);
    ~BoostSession() override;

    void linkToDeath();
    ndk::ScopedAStatus acquire(const std::string& in_profileName, int32_t in_hintDurationMs) override;
    ndk::ScopedAStatus release(const std::string& in_profileName) override;
    ndk::ScopedAStatus close() override;

    // Dump session state
    void dumpSession(std::string& result);

    // Method for MagicBoost to access its manager
    ::rockchip::power::MagicBoostManager* getManager();

private:
    static void binderDiedCallback(void* cookie);
    void onDied();

    MagicBoost* mService; // Pointer back to the main service
    BoostSessionTag mTag;
    ndk::ScopedAIBinder_DeathRecipient mDeathRecipient;
    std::mutex mMutex;
    std::vector<::rockchip::power::Profile> mAcquiredProfiles;
};

}  // namespace implementation
}  // namespace power
}  // namespace hardware
}  // namespace rockchip
}  // namespace aidl 
