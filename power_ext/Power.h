/*
 * Copyright (c) 2020 Rockchip Electronics Co., Ltd
 */

#pragma once

#include <aidl/android/hardware/power/BnPower.h>
#include <MagicBoostManager.h>

#define VERSION "version 14.0, add MagicBoost support"

#define APEX_CONFIG_PATH_PREFIX std::string("/apex/com.rockchip.power_ext/etc/")
#define VENDOR_CONFIG_PATH_PREFIX std::string("/vendor/etc/")

namespace aidl {
namespace android {
namespace hardware {
namespace power {
namespace impl {
namespace rockchip {

using ::rockchip::power::MagicBoostManager;

class Power : public BnPower {
public:
    explicit Power(MagicBoostManager* manager);
    ndk::ScopedAStatus setMode(Mode type, bool enabled) override;
    ndk::ScopedAStatus isModeSupported(Mode type, bool* _aidl_return) override;
    ndk::ScopedAStatus setBoost(Boost type, int32_t durationMs) override;
    ndk::ScopedAStatus isBoostSupported(Boost type, bool* _aidl_return) override;
    ndk::ScopedAStatus createHintSession(int32_t tgid, int32_t uid,
                                         const std::vector<int32_t>& threadIds,
                                         int64_t durationNanos,
                                         std::shared_ptr<IPowerHintSession>* _aidl_return) override;
    ndk::ScopedAStatus getHintSessionPreferredRate(int64_t* outNanoseconds) override;
    binder_status_t dump(int fd, const char **args, unsigned int numArgs) override;

private:
    MagicBoostManager* mManager;
    int8_t _boot_complete = -1;
    bool _spec_config_loaded = false;
    std::vector<std::shared_ptr<IPowerHintSession>> mPowerHintSessions;

    void getSupportedPlatform();
};

}  // namespace rockchip
}  // namespace impl
}  // namespace power
}  // namespace hardware
}  // namespace android
}  // namespace aidl
