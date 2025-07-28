#include "MagicBoost.h"
#include "BoostSession.h"

#include <android-base/logging.h>

namespace aidl {
namespace rockchip {
namespace hardware {
namespace power {
namespace implementation {

ndk::ScopedAStatus MagicBoost::openSession(const BoostSessionTag& in_tag,
                                           std::shared_ptr<IBoostSession>* _aidl_return) {
    LOG(INFO) << "MagicBoost::openSession";
    *_aidl_return = ndk::SharedRefBase::make<BoostSession>();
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

ndk::ScopedAStatus MagicBoost::getAvailableProfiles(std::vector<BoostProfile>* _aidl_return) {
    LOG(INFO) << "MagicBoost::getAvailableProfiles";
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus MagicBoost::isProfileSupported(const std::string& in_profileName, bool* _aidl_return) {
    LOG(INFO) << "MagicBoost::isProfileSupported";
    *_aidl_return = true;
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

}  // namespace implementation
}  // namespace power
}  // namespace hardware
}  // namespace rockchip
}  // namespace aidl 