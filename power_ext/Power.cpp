/*
 * Copyright (c) 2020 Rockchip Electronics Co., Ltd
 */

#include "Power.h"
#include "PowerHintSession.h"
#include <aidl/android/hardware/power/Boost.h>
#define LOG_TAG "PowerAIDL"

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

#define VERSION "version 14.0, add MagicBoost support"

static int is_inited = 0;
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

void Power::initPlatform() {

    if (is_inited || (_boot_complete <= 0)) return;

    ALOGI(VERSION);
    is_inited = 1;
}

void Power::getSupportedPlatform() {
    if (_mode_support_int < 0) {
        _boost_support_int = property_get_int64("ro.vendor.power.boost_support", 0x003F);
        // Disable power save by default.
        _mode_support_int = property_get_int64("ro.vendor.power.mode_support", 0x7FFF & 0xDF9F);
        ALOGI("Initial with boost: %" PRId64", mode: %" PRId64,
              _boost_support_int, _mode_support_int);
    }

    if (_boot_complete <= 0) {
        _boot_complete = property_get_bool("vendor.boot_completed", 0);
        PW_LOG_DEBUG("Boot complete: %s", _boot_complete?"true":"false");
    }
    initPlatform();
}

ndk::ScopedAStatus Power::setMode(Mode type, bool enabled) {
    if (!mManager) return ndk::ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);

    std::string profileName;
    switch (type) {
        case Mode::LAUNCH:
            profileName = "app_lunch";
        break;
        case Mode::EXPENSIVE_RENDERING:
            profileName = "expensive_rendering";
        break;
        case Mode::INTERACTIVE:
            profileName = "interactive";
        break;
        case Mode::DEVICE_IDLE:
            profileName = "device_idle";
        break;
        case Mode::DISPLAY_INACTIVE:
            profileName = "display_inactive";
        break;
        case Mode::AUDIO_STREAMING_LOW_LATENCY:
            profileName = "audio_streaming_low_latency";
        break;
        case Mode::CAMERA_STREAMING_SECURE:
            profileName = "camera_streaming_secure";
        break;
        case Mode::CAMERA_STREAMING_LOW:
            profileName = "camera_streaming_low";
        break;
        case Mode::CAMERA_STREAMING_MID:
            profileName = "camera_streaming_mid";
        break;
        case Mode::CAMERA_STREAMING_HIGH:
            profileName = "camera_streaming_high";
        break;
        case Mode::GAME:
            profileName = "game";
        break;
        case Mode::GAME_LOADING:
            profileName = "game_loading";
        break;
        default:
            return ndk::ScopedAStatus::ok(); // Ignore unsupported modes
    }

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
    if (!mManager) return ndk::ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);

    // In case boost can not be released, set a default duration of 500ms
    if (durationMs == 0) {
        durationMs = 500;
    }

    std::string profileName;
    switch (type) {
        case Boost::INTERACTION:
            profileName = "interaction";
        break;
        case Boost::DISPLAY_UPDATE_IMMINENT:
            profileName = "display_update_imminent";
        break;
        case Boost::ML_ACC:
            profileName = "ml_acc";
        break;
        case Boost::AUDIO_LAUNCH:
            profileName = "audio_launch";
        break;
        case Boost::CAMERA_LAUNCH:
            profileName = "camera_launch";
        break;
        case Boost::CAMERA_SHOT:
            profileName = "camera_shot";
        break;
        default:
            return ndk::ScopedAStatus::ok(); // Ignore unsupported boosts
    }

    ::rockchip::power::Profile profile;
    if (mManager->getProfile(profileName, profile)) {
        profile.acquire(durationMs);
    } else {
        ALOGW("Profile %s not found", profileName.c_str());
    }
    return ndk::ScopedAStatus::ok();
}

/**
 * _PLACEHOLDER_,           DOUBLE_TAP_TO_WAKE,     LOW_POWER,              SUSTAINED_PERFORMANCE,
 * FIXED_PERFORMANCE,       VR,                     LAUNCH,                 EXPENSIVE_RENDERING,
 * INTERACTIVE,             DEVICE_IDLE,            DISPLAY_INACTIVE,       AUDIO_STREAMING_LOW_LATENCY,
 * CAMERA_STREAMING_SECURE, CAMERA_STREAMING_LOW,   CAMERA_STREAMING_MID,   CAMERA_STREAMING_HIGH,
 * GAME,                    GAME_LOADING
 */
ScopedAStatus Power::isModeSupported(Mode type, bool* _aidl_return) {
    PW_LOG_DEBUG("Power isModeSupported: %d", static_cast<int32_t>(type));
    getSupportedPlatform();
    switch (type) {
        case Mode::DOUBLE_TAP_TO_WAKE:
            *_aidl_return = 0x4000 & _mode_support_int;
        break;
        case Mode::LOW_POWER:
            *_aidl_return = 0x2000 & _mode_support_int;
        break;
        case Mode::SUSTAINED_PERFORMANCE:
            *_aidl_return = 0x1000 & _mode_support_int;
        break;
        case Mode::FIXED_PERFORMANCE:
            *_aidl_return = 0x0800 & _mode_support_int;
        break;
        case Mode::VR:
            *_aidl_return = 0x0400 & _mode_support_int;
        break;
        case Mode::LAUNCH:
            *_aidl_return = 0x0200 & _mode_support_int;
        break;
        case Mode::EXPENSIVE_RENDERING:
            *_aidl_return = 0x0100 & _mode_support_int;
        break;
        case Mode::INTERACTIVE:
            *_aidl_return = 0x0080 & _mode_support_int;
        break;
        case Mode::DEVICE_IDLE:
            *_aidl_return = 0x0040 & _mode_support_int;
        break;
        case Mode::DISPLAY_INACTIVE:
            *_aidl_return = 0x0020 & _mode_support_int;
        break;
        case Mode::AUDIO_STREAMING_LOW_LATENCY:
            *_aidl_return = 0x0010 & _mode_support_int;
        break;
        case Mode::CAMERA_STREAMING_SECURE:
            *_aidl_return = 0x0008 & _mode_support_int;
        break;
        case Mode::CAMERA_STREAMING_LOW:
            *_aidl_return = 0x0004 & _mode_support_int;
        break;
        case Mode::CAMERA_STREAMING_MID:
            *_aidl_return = 0x0002 & _mode_support_int;
        break;
        case Mode::CAMERA_STREAMING_HIGH:
            *_aidl_return = 0x0001 & _mode_support_int;
        break;
        default:
            *_aidl_return = false;
        break;
    }
    return ScopedAStatus::ok();
}

/**
 * Boost type defined from:
 * hardware/interfaces/power/aidl/android/hardware/power/Boost.aidl
 *
 * platform : _PLACEHOLDER_, _PLACEHOLDER_, INTERACTION,  DISPLAY_UPDATE_IMMINENT,
 *            ML_AAC,        AUDIO_LAUNCH,  CAMERA_LUNCH, CAMERA_SHOT
 *
 * rk3399 : 0x003F
 * rk3326 : 0x003F
 * ...
 */
ScopedAStatus Power::isBoostSupported(Boost type, bool* _aidl_return) {
    PW_LOG_DEBUG("Power isBoostSupported: %d", static_cast<int32_t>(type));
    getSupportedPlatform();
    switch (type) {
        // Touch screen
        case Boost::INTERACTION:
            *_aidl_return = 0x0020 & _boost_support_int;
        break;
        // Refresh screen
        case Boost::DISPLAY_UPDATE_IMMINENT:
            *_aidl_return = 0x0010 & _boost_support_int;
        break;
        // ML accelerator
        case Boost::ML_ACC:
            *_aidl_return = 0x0008 & _boost_support_int;
        break;
        case Boost::AUDIO_LAUNCH:
            *_aidl_return = 0x0004 & _boost_support_int;
        break;
        case Boost::CAMERA_LAUNCH:
            *_aidl_return = 0x0002 & _boost_support_int;
        break;
        case Boost::CAMERA_SHOT:
            *_aidl_return = 0x0001 & _boost_support_int;
        break;
        default:
            *_aidl_return = false;
        break;
    }
    return ScopedAStatus::ok();
}

ScopedAStatus Power::createHintSession(int32_t, int32_t, const std::vector<int32_t>& tids, int64_t,
                                       std::shared_ptr<IPowerHintSession>* _aidl_return) {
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
    *outNanoseconds = std::chrono::nanoseconds(1ms).count();
    return ScopedAStatus::ok();
}

binder_status_t Power::dump(int fd, const char** args, uint32_t numArgs) {
    std::string result;

    result += "---------- Standard Power HAL State ----------\n";
    result += "Hint Sessions: " + std::to_string(mPowerHintSessions.size()) + "\n";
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
        result += "  trace        - Include currently traced profiles in output\n\n";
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
