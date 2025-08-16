/*
 * Copyright (c) 2020 Rockchip Electronics Co., Ltd
 */

#include "Power.h"
#include "PowerHintSession.h"
#include <aidl/android/hardware/power/Boost.h>

#include <android-base/logging.h>
#include <cutils/properties.h>
#include <string>
#include <log/log.h>
#include <dirent.h>
#include <inttypes.h>

#include <android-base/file.h>
#include <android-base/logging.h>
#include <android-base/properties.h>
#include <android-base/stringprintf.h>
#include <android-base/strings.h>

static bool kDebug = false;

using ::android::base::StringPrintf;

namespace aidl {
namespace android {
namespace hardware {
namespace power {
namespace impl {
namespace rockchip {

using namespace std::chrono_literals;
using ndk::ScopedAStatus;

#define PW_LOG_DEBUG(...) if (kDebug) ALOGD(__VA_ARGS__)

Power::Power(MagicBoostManager* manager) : mManager(manager) {}

void Power::getSupportedPlatform() {
    if (_boot_complete <= 0) {
        _boot_complete = property_get_bool("vendor.boot_completed", 0);
        PW_LOG_DEBUG("Boot complete: %s", _boot_complete?"true":"false");
    } else {
        // Boot complete, enable MagicBoostManager
        mManager->setEnabled(true);
    }

    // 如果已经加载了spec config，则不加载
    if (_spec_config_loaded) {
        return;
    }

    // 加载默认的 apex config
    mManager->loadConfig(APEX_CONFIG_PATH_PREFIX + "magic_boost.json");

    // 加载额外的，可覆盖的 spec config，比如平台
    std::string platform = ::android::base::GetProperty("ro.board.platform", "");
    if (!platform.empty()) {
        PW_LOG_DEBUG("Loading spec config for platform: %s", platform.c_str());
        mManager->loadConfig(APEX_CONFIG_PATH_PREFIX + "magic_boost_" + platform + ".json");
        mManager->loadConfig(VENDOR_CONFIG_PATH_PREFIX + "magic_boost_" + platform + ".json");
    }

    // 加载额外的，可覆盖的 spec config，比如机型
    std::string model = ::android::base::GetProperty("ro.product.odm.model", "");
    if (!model.empty()) {
        PW_LOG_DEBUG("Loading spec config for model: %s", model.c_str());
        mManager->loadConfig(APEX_CONFIG_PATH_PREFIX + "magic_boost_" + model + ".json");
        mManager->loadConfig(VENDOR_CONFIG_PATH_PREFIX + "magic_boost_" + model + ".json");
    }

    _spec_config_loaded = true;
}

ndk::ScopedAStatus Power::setMode(Mode type, bool enabled) {
    getSupportedPlatform();
    if (!mManager) return ndk::ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);

    std::string profileName = toString(type);

    ::rockchip::power::Profile profile;
    if (mManager->getProfile(profileName, profile)) {
        if (enabled) {
            profile.acquire(0); // Acquire indefinitely for modes
        } else {
            profile.release();
        }
    } else {
        ALOGW("Profile %s not found", profileName.c_str());
    }
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus Power::setBoost(Boost type, int32_t durationMs) {
    getSupportedPlatform();
    if (!mManager) return ndk::ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);

    // In case boost can not be released, set a default duration of 500ms
    if (durationMs == 0) {
        durationMs = 500;
    }

    std::string profileName = toString(type);

    ::rockchip::power::Profile profile;
    if (mManager->getProfile(profileName, profile)) {
        profile.acquire(durationMs);
    } else {
        ALOGW("Profile %s not found", profileName.c_str());
    }
    return ndk::ScopedAStatus::ok();
}

ScopedAStatus Power::isModeSupported(Mode type, bool* _aidl_return) {
    getSupportedPlatform();
    std::string modeName = toString(type);
    PW_LOG_DEBUG("Power isModeSupported: %s", modeName.c_str());
    ::rockchip::power::Profile profile;
    *_aidl_return = mManager->getProfile(modeName, profile);
    return ScopedAStatus::ok();
}

ScopedAStatus Power::isBoostSupported(Boost type, bool* _aidl_return) {
    getSupportedPlatform();
    std::string boostName = toString(type);
    PW_LOG_DEBUG("Power isBoostSupported: %s", boostName.c_str());
    ::rockchip::power::Profile profile;
    *_aidl_return = mManager->getProfile(boostName, profile);
    return ScopedAStatus::ok();
}

ScopedAStatus Power::createHintSession(int32_t, int32_t, const std::vector<int32_t>& tids, int64_t,
                                       std::shared_ptr<IPowerHintSession>* _aidl_return) {
    getSupportedPlatform();
    if (tids.size() == 0) {
        *_aidl_return = nullptr;
        return ScopedAStatus::fromExceptionCode(EX_ILLEGAL_ARGUMENT);
    }
    std::shared_ptr<IPowerHintSession> powerHintSession =
            ndk::SharedRefBase::make<PowerHintSession>();
    mPowerHintSessions.push_back(powerHintSession);
    *_aidl_return = powerHintSession;
    return ScopedAStatus::ok();
}

ScopedAStatus Power::getHintSessionPreferredRate(int64_t* outNanoseconds) {
    getSupportedPlatform();
    *outNanoseconds = std::chrono::nanoseconds(1ms).count();
    return ScopedAStatus::ok();
}

binder_status_t Power::dump(int fd, const char** args, uint32_t numArgs) {
    std::string result;

    result += "---------- Standard Power HAL State ----------\n";
    result += "Hint Sessions: " + std::to_string(mPowerHintSessions.size()) + "\n";
    result += "Version: " + std::string(VERSION) + "\n";
    result += "------------------------------------------\n\n";

    uint32_t typeMask = 0x01;
    if (!mManager) {
        result += "MagicBoostManager is not available.\n";
        write(fd, result.c_str(), result.length());
        return STATUS_OK;
    }

    for (uint32_t i = 0; i < numArgs; i++) {
        if (strcmp(args[i], "debug_on") == 0) {
            mManager->setDebug(true);
            kDebug = true;
        } else if (strcmp(args[i], "trace_on") == 0) {
            mManager->startTrace();
        } else if (strcmp(args[i], "debug_off") == 0) {
            mManager->setDebug(false);
        } else if (strcmp(args[i], "trace_off") == 0) {
            mManager->stopTrace();
        } else if (strcmp(args[i], "enable") == 0) {
            mManager->setEnabled(true);
        } else if (strcmp(args[i], "disable") == 0) {
            mManager->setEnabled(false);
        } else if (strcmp(args[i], "profiles") == 0) {
            typeMask |= 0x02;
        } else if (strcmp(args[i], "trace") == 0) {
            typeMask |= 0x04;
        } else if (strcmp(args[i], "load") == 0) {
            if (i + 1 < numArgs) {
                result = "Loading config file: " + std::string(args[i+1]) + "\n";
                mManager->loadConfig(args[i+1]);
            } else {
                result = "Usage: dumpsys android.hardware.power.IPower/default load <config_file>\n";
            }
            write(fd, result.c_str(), result.length());
            return STATUS_OK;
        }
    }

    mManager->dump(result, typeMask);

    if (typeMask == 0x01) {
        result += "------------------------------------------\n\n";
        result += "---------- Usage ----------\n";
        result += "dumpsys android.hardware.power.IPower/default [options]\n\n";
        result += "Options:\n";
        result += "  enable       - Enable the MagicBoost manager\n";
        result += "  disable      - Disable the MagicBoost manager, release all locks\n";
        result += "  debug_on     - Enable detailed debug logging\n";
        result += "  debug_off    - Disable detailed debug logging\n";
        result += "  trace_on     - Start tracing indefinite profile locks\n";
        result += "  trace_off    - Stop tracing and clear trace data\n";
        result += "  profiles     - Include available profiles information in output\n";
        result += "  trace        - Include currently traced profiles in output\n";
        result += "  load <file>  - Load a custom config file\n\n";
        result += "Examples:\n";
        result += "  dumpsys android.hardware.power.IPower/default debug_on profiles\n";
        result += "  dumpsys android.hardware.power.IPower/default trace_on\n";
        result += "  dumpsys android.hardware.power.IPower/default trace\n";
    }
    write(fd, result.c_str(), result.length());
    return STATUS_OK;
}

}  // namespace rockchip
}  // namespace impl
}  // namespace power
}  // namespace hardware
}  // namespace android
}  // namespace aidl
