#pragma once

#include <aidl/rockchip/hardware/power/BnMagicBoost.h>
#include <aidl/rockchip/hardware/power/IBoostSessionCallback.h>
#include <MagicBoostManager.h>
#include <mutex>
#include <map>
#include <memory>
#include <android/binder_ibinder.h>

namespace aidl {
namespace rockchip {
namespace hardware {
namespace power {
namespace implementation {

class BoostSession;

class MagicBoost : public BnMagicBoost {
public:
    explicit MagicBoost(::rockchip::power::MagicBoostManager* manager);
    ~MagicBoost() override;
    
    ndk::ScopedAStatus openSession(const BoostSessionTag& in_tag,
                                   std::shared_ptr<IBoostSession>* _aidl_return) override;
    ndk::ScopedAStatus openSessionAsync(const BoostSessionTag& in_tag,
                                        const std::shared_ptr<IBoostSessionCallback>& cb) override;
    ndk::ScopedAStatus registerBoostConfig(const BoostConfig& in_config) override;
    ndk::ScopedAStatus unregisterBoostConfig(const std::string& in_configName) override;
    ndk::ScopedAStatus getAvailableProfiles(std::vector<BoostProfile>* _aidl_return) override;
    ndk::ScopedAStatus isProfileSupported(const std::string& in_profileName, bool* _aidl_return) override;
    ndk::ScopedAStatus boostProcess(int32_t in_pid, int32_t in_durationMs) override;
    ndk::ScopedAStatus setThreadAffinity(int32_t in_tid, int32_t in_cpuMask) override;
    ndk::ScopedAStatus enableBoostGlobal(bool in_enable) override;
    
    // Method for session to remove itself upon death
    void removeSession(const AIBinder* who);
    ::rockchip::power::MagicBoostManager* getManager() { return mManager; }

    // Dump
    binder_status_t dump(int fd, const char** args, uint32_t numArgs) override;

private:
    ::rockchip::power::MagicBoostManager* mManager; // Now a raw pointer
    std::mutex mSessionMutex;
    std::map<AIBinder*, std::shared_ptr<BoostSession>> mSessions;
};

}  // namespace implementation
}  // namespace power
}  // namespace hardware
}  // namespace rockchip
}  // namespace aidl
