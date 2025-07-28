#include <android/binder_manager.h>
#include <android/binder_process.h>
#include <android-base/logging.h>

#include "MagicBoost.h"

using aidl::rockchip::hardware::power::implementation::MagicBoost;

int main() {
    ABinderProcess_setThreadPoolMaxThreadCount(0);
    std::shared_ptr<MagicBoost> magicBoost = ndk::SharedRefBase::make<MagicBoost>();
    const std::string instance = std::string() + MagicBoost::descriptor + "/default";
    binder_status_t status = AServiceManager_addService(magicBoost->asBinder().get(), instance.c_str());
    CHECK_EQ(status, STATUS_OK);
    ABinderProcess_joinThreadPool();
    return EXIT_FAILURE; // should not reach
} 