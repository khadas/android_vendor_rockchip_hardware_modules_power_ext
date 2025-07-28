#pragma once

#include <aidl/rockchip/hardware/power/BnMagicBoost.h>

namespace aidl {
namespace rockchip {
namespace hardware {
namespace power {
namespace implementation {

class MagicBoost : public BnMagicBoost {
public:
    ndk::ScopedAStatus openSession(const BoostSessionTag& in_tag,
                                   std::shared_ptr<IBoostSession>* _aidl_return) override;
    ndk::ScopedAStatus registerBoostConfig(const BoostConfig& in_config) override;
    ndk::ScopedAStatus unregisterBoostConfig(const std::string& in_configName) override;
    ndk::ScopedAStatus getAvailableProfiles(std::vector<BoostProfile>* _aidl_return) override;
    ndk::ScopedAStatus isProfileSupported(const std::string& in_profileName, bool* _aidl_return) override;
    ndk::ScopedAStatus boostProcess(int32_t in_pid, int32_t in_durationMs) override;
    ndk::ScopedAStatus setThreadAffinity(int32_t in_tid, int32_t in_cpuMask) override;
    ndk::ScopedAStatus enableBoostGlobal(bool in_enable) override;
};

}  // namespace implementation
}  // namespace power
}  // namespace hardware
}  // namespace rockchip
}  // namespace aidl 