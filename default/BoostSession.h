#pragma once

#include <aidl/rockchip/hardware/power/BnBoostSession.h>
#include <aidl/rockchip/hardware/power/BoostProfile.h>

namespace aidl {
namespace rockchip {
namespace hardware {
namespace power {
namespace implementation {

class BoostSession : public BnBoostSession {
public:
    ndk::ScopedAStatus acquire(const std::string& in_profileName, int32_t in_hintDurationMs) override;
    ndk::ScopedAStatus release(const std::string& in_profileName) override;
    ndk::ScopedAStatus close() override;
};

}  // namespace implementation
}  // namespace power
}  // namespace hardware
}  // namespace rockchip
}  // namespace aidl 