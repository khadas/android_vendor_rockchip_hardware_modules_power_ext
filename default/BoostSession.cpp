#include "BoostSession.h"

#include <android-base/logging.h>

namespace aidl {
namespace rockchip {
namespace hardware {
namespace power {
namespace implementation {

ndk::ScopedAStatus BoostSession::acquire(const std::string& in_profileName, int32_t in_hintDurationMs) {
    LOG(INFO) << "BoostSession::acquire " << in_profileName << " " << in_hintDurationMs;
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus BoostSession::release(const std::string& in_profileName) {
    LOG(INFO) << "BoostSession::release " << in_profileName;
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus BoostSession::close() {
    LOG(INFO) << "BoostSession::close";
    return ndk::ScopedAStatus::ok();
}

}  // namespace implementation
}  // namespace power
}  // namespace hardware
}  // namespace rockchip
}  // namespace aidl 