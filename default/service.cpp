#include "MagicBoost.h"
#include <MagicBoostManager.h>
#include <android/binder_manager.h>
#include <android/binder_process.h>
#include <android-base/logging.h>

using aidl::rockchip::hardware::power::implementation::MagicBoost;
using ::rockchip::power::MagicBoostManager;

int main() {
    ABinderProcess_setThreadPoolMaxThreadCount(1);
    ABinderProcess_startThreadPool();

    // Create the singleton MagicBoostManager
    auto manager = std::make_shared<MagicBoostManager>();
    manager->setDebug(false); // Default to debug off

    // Create the MagicBoost service, injecting the manager
    auto service = ndk::SharedRefBase::make<MagicBoost>(manager.get());

    const std::string instance = std::string() + MagicBoost::descriptor + "/default";
    binder_status_t status = AServiceManager_addService(service->asBinder().get(), instance.c_str());
    CHECK(status == STATUS_OK);
    LOG(INFO) << "MagicBoost service is ready.";

    ABinderProcess_joinThreadPool();
    return 0;
} 