/*
 * Copyright (c) 2020 Rockchip Electronics Co., Ltd
 */
#include "Power.h"
#include <MagicBoost.h> // Include the custom MagicBoost manager
#include <MagicBoostManager.h>
#include <android-base/logging.h>
#include <android/binder_manager.h>
#include <android/binder_process.h>

using ::aidl::android::hardware::power::impl::rockchip::Power;
using ::aidl::rockchip::hardware::power::implementation::MagicBoost;
using ::rockchip::power::MagicBoostManager;

int main() {
    ABinderProcess_setThreadPoolMaxThreadCount(4); // One for each service, plus potential callbacks
    ABinderProcess_startThreadPool();
    LOG(INFO) << "Rockchip Power AIDL services starting...";

    // Create the singleton MagicBoostManager that both services will share
    auto manager = std::make_shared<MagicBoostManager>();
    manager->setDebug(false); // Default to debug off

    // Create and register the standard Power HAL service
    auto standardPowerService = ndk::SharedRefBase::make<Power>(manager.get());
    // Create and register the custom MagicBoost extension service
    auto magicBoostService = ndk::SharedRefBase::make<MagicBoost>(manager.get());

    ndk::SpAIBinder spsBinder = standardPowerService->asBinder();

    // set as extension
    CHECK(STATUS_OK == AIBinder_setExtension(spsBinder.get(), magicBoostService->asBinder().get()));

    const std::string instance_power = std::string() + Power::descriptor + "/default";
    binder_status_t status_power = AServiceManager_addService(spsBinder.get(), instance_power.c_str());
    CHECK_EQ(status_power, STATUS_OK);
    LOG(INFO) << "Registered Standard and Extension Power AIDL service.";

    ABinderProcess_joinThreadPool();
    LOG(ERROR) << "Rockchip Power AIDL services shutting down.";
    return EXIT_FAILURE;  // should not reach
}
