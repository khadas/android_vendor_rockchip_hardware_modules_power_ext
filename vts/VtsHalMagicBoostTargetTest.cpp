#include <gtest/gtest.h>
#include <android/binder_manager.h>
#include <android/binder_auto_utils.h>
#include <android/binder_process.h>
#include <aidl/rockchip/hardware/power/IMagicBoost.h>
#include <aidl/rockchip/hardware/power/IBoostSession.h>
#include <aidl/android/hardware/power/IPower.h>
#include <android-base/file.h>
#include <thread>
#include <vector>
#include <chrono>
#include <unistd.h> // for getpid()

using aidl::rockchip::hardware::power::IMagicBoost;
using aidl::rockchip::hardware::power::IBoostSession;
using aidl::rockchip::hardware::power::BoostSessionTag;
using aidl::android::hardware::power::IPower;
using namespace std::chrono_literals;

// Helper function to read a sysfs node
static bool readValue(const std::string& path, std::string& value) {
    if (!android::base::ReadFileToString(path, &value)) {
        return false;
    }
    if (!value.empty() && value.back() == '\n') {
        value.pop_back();
    }
    return true;
}

class MagicBoostHalTest : public ::testing::Test {
public:
    void SetUp() override {
#ifdef AS_EXTENSION
        const std::string instance = std::string() + IPower::descriptor + "/default";
        // Use waitForService as recommended to avoid deprecated warnings
        auto binder = ndk::SpAIBinder(AServiceManager_waitForService(instance.c_str()));
        ASSERT_NE(nullptr, binder.get());

        std::shared_ptr<IPower> powerService = IPower::fromBinder(binder);
        ASSERT_NE(powerService, nullptr);

        // Getting the extension
        ndk::SpAIBinder magicBoostBinder;
        ASSERT_EQ(STATUS_OK, AIBinder_getExtension(binder.get(), magicBoostBinder.getR()));
        ASSERT_NE(nullptr, magicBoostBinder.get());
        service = IMagicBoost::fromBinder(magicBoostBinder);
#else
        const std::string instance = std::string() + IMagicBoost::descriptor + "/default";
        // Use waitForService as recommended to avoid deprecated warnings
        auto binder = ndk::SpAIBinder(AServiceManager_waitForService(instance.c_str()));
        service = IMagicBoost::fromBinder(binder);
#endif
        ASSERT_NE(service, nullptr);

        ASSERT_TRUE(readValue(cpu0_info_max_freq_path, cpu0_info_max_freq));
        ASSERT_TRUE(readValue(cpu0_min_freq_path, cpu0_min_freq));

        // Not equal before any profile acquisition
        ASSERT_NE(cpu0_min_freq, cpu0_info_max_freq);
    }

    std::shared_ptr<IMagicBoost> service;

    // Verify the min frequency of CPU0 equal to the max frequency
    const std::string cpu0_info_max_freq_path = "/sys/devices/system/cpu/cpufreq/policy4/cpuinfo_max_freq";
    const std::string cpu0_min_freq_path = "/sys/devices/system/cpu/cpufreq/policy4/scaling_min_freq";

    std::string cpu0_info_max_freq;
    std::string cpu0_min_freq;
};

TEST_F(MagicBoostHalTest, OpenSessionWithInvalidTag) {
    std::shared_ptr<IBoostSession> session;
    
    // Test with invalid tid
    BoostSessionTag invalid_tid_tag = {.pid = getpid(), .tid = 0, .tag = "InvalidTid"};
    auto status = service->openSession(invalid_tid_tag, &session);
    ASSERT_FALSE(status.isOk());
    ASSERT_EQ(status.getExceptionCode(), EX_ILLEGAL_ARGUMENT);
    ASSERT_EQ(session, nullptr);
}

TEST_F(MagicBoostHalTest, OpenSessionWithMismatchedPid) {
    std::shared_ptr<IBoostSession> session;
    // Test with a fake PID
    BoostSessionTag mismatched_pid_tag = {.pid = getpid() + 1, .tid = 123, .tag = "MismatchedPid"};
    auto status = service->openSession(mismatched_pid_tag, &session);
    ASSERT_FALSE(status.isOk());
    ASSERT_EQ(status.getExceptionCode(), EX_SECURITY);
    ASSERT_EQ(session, nullptr);
}


TEST_F(MagicBoostHalTest, SessionAcquireAndAutoRelease) {
    std::string new_freq;
    ASSERT_TRUE(readValue(cpu0_min_freq_path, new_freq));
    ASSERT_NE(new_freq, cpu0_info_max_freq);
    
    std::shared_ptr<IBoostSession> session;
    BoostSessionTag tag = {.pid = getpid(), .tid = 123, .tag = "TestAutoRelease"};
    ASSERT_TRUE(service->openSession(tag, &session).isOk());
    ASSERT_NE(session, nullptr);

    // Acquire for 1s
    ASSERT_TRUE(session->acquire("cpu_base_highest", 1000).isOk());
    std::this_thread::sleep_for(100ms);

    // Verify the min frequency is boosted
    ASSERT_TRUE(readValue(cpu0_min_freq_path, new_freq));
    ASSERT_EQ(new_freq, cpu0_info_max_freq);

    // Wait for auto-release
    std::this_thread::sleep_for(1200ms);
    ASSERT_TRUE(readValue(cpu0_min_freq_path, new_freq));
    ASSERT_NE(new_freq, cpu0_info_max_freq);
    
    ASSERT_TRUE(session->close().isOk());
}

TEST_F(MagicBoostHalTest, SessionAcquireAndManualRelease) {
    std::string new_freq;
    ASSERT_TRUE(readValue(cpu0_min_freq_path, new_freq));
    ASSERT_NE(new_freq, cpu0_info_max_freq);

    std::shared_ptr<IBoostSession> session;
    BoostSessionTag tag = {.pid = getpid(), .tid = 123, .tag = "TestManualRelease"};
    ASSERT_TRUE(service->openSession(tag, &session).isOk());
    ASSERT_NE(session, nullptr);

    ASSERT_TRUE(session->acquire("cpu_base_highest", 2000).isOk());
    std::this_thread::sleep_for(100ms);
    
    ASSERT_TRUE(readValue(cpu0_min_freq_path, new_freq));
    ASSERT_EQ(new_freq, cpu0_info_max_freq);

    ASSERT_TRUE(session->release("cpu_base_highest").isOk());
    std::this_thread::sleep_for(100ms); // Give time for release to take effect

    ASSERT_TRUE(readValue(cpu0_min_freq_path, new_freq));
    ASSERT_NE(new_freq, cpu0_info_max_freq);

    ASSERT_TRUE(session->close().isOk());
}


TEST_F(MagicBoostHalTest, TwoSessionsConcurrentAcquire) {
    std::string new_freq;
    ASSERT_TRUE(readValue(cpu0_min_freq_path, new_freq));
    ASSERT_NE(new_freq, cpu0_info_max_freq);

    std::shared_ptr<IBoostSession> session1, session2;
    BoostSessionTag tag1 = {.pid = getpid(), .tid = 222, .tag = "TestConcurrent1"};
    BoostSessionTag tag2 = {.pid = getpid(), .tid = 444, .tag = "TestConcurrent2"};
    ASSERT_TRUE(service->openSession(tag1, &session1).isOk());
    ASSERT_TRUE(service->openSession(tag2, &session2).isOk());

    // Session 1 acquires for 800ms
    ASSERT_TRUE(session1->acquire("cpu_base_highest", 800).isOk());
    // Session 2 acquires for 1500ms
    ASSERT_TRUE(session2->acquire("cpu_base_highest", 1500).isOk());

    std::this_thread::sleep_for(100ms);
    ASSERT_TRUE(readValue(cpu0_min_freq_path, new_freq));
    ASSERT_EQ(new_freq, cpu0_info_max_freq); // Should be boosted

    // Wait 1000ms. Session 1's lock expires, but session 2's is still active.
    std::this_thread::sleep_for(900ms);
    std::string midway_freq;
    ASSERT_TRUE(readValue(cpu0_min_freq_path, midway_freq));
    ASSERT_EQ(new_freq, midway_freq); // Should still be boosted

    // Wait another 700ms (total 1700ms). Session 2's lock expires.
    std::this_thread::sleep_for(700ms);
    std::string final_freq;
    ASSERT_TRUE(readValue(cpu0_min_freq_path, final_freq));
    ASSERT_NE(new_freq, final_freq); // Should be restored

    session1->close();
    session2->close();
}

TEST_F(MagicBoostHalTest, ConcurrentAutoAndManualRelease) {
    std::string new_freq;
    ASSERT_TRUE(readValue(cpu0_min_freq_path, new_freq));
    ASSERT_NE(new_freq, cpu0_info_max_freq);

    std::shared_ptr<IBoostSession> session1, session2;
    BoostSessionTag tag1 = {.pid = getpid(), .tid = 333, .tag = "TestAutoRelease"};
    BoostSessionTag tag2 = {.pid = getpid(), .tid = 555, .tag = "TestManualRelease"};
    ASSERT_TRUE(service->openSession(tag1, &session1).isOk());
    ASSERT_TRUE(service->openSession(tag2, &session2).isOk());

    // Session 1 acquires for 1000ms (auto release)
    ASSERT_TRUE(session1->acquire("cpu_base_highest", 1000).isOk());
    // Session 2 acquires with 0 duration (manual release required)
    ASSERT_TRUE(session2->acquire("cpu_base_highest", 0).isOk());

    std::this_thread::sleep_for(100ms);
    ASSERT_TRUE(readValue(cpu0_min_freq_path, new_freq));
    ASSERT_EQ(new_freq, cpu0_info_max_freq); // Should be boosted

    // Wait 1200ms. Session 1's lock expires, but session 2's is still active.
    std::this_thread::sleep_for(1200ms);
    std::string midway_freq;
    ASSERT_TRUE(readValue(cpu0_min_freq_path, midway_freq));
    ASSERT_EQ(new_freq, midway_freq); // Should still be boosted due to session 2

    // Manually release session 2
    ASSERT_TRUE(session2->release("cpu_base_highest").isOk());
    std::this_thread::sleep_for(100ms);
    std::string final_freq;
    ASSERT_TRUE(readValue(cpu0_min_freq_path, final_freq));
    ASSERT_NE(new_freq, final_freq); // Should be restored

    session1->close();
    session2->close();
}

TEST_F(MagicBoostHalTest, ConcurrentManualAndAutoRelease) {
    std::string new_freq;
    ASSERT_TRUE(readValue(cpu0_min_freq_path, new_freq));
    ASSERT_NE(new_freq, cpu0_info_max_freq);

    std::shared_ptr<IBoostSession> session1, session2, session3;
    BoostSessionTag tag1 = {.pid = getpid(), .tid = 333, .tag = "TestAutoRelease"};
    BoostSessionTag tag2 = {.pid = getpid(), .tid = 555, .tag = "TestManualRelease"};
    BoostSessionTag tag3 = {.pid = getpid(), .tid = 777, .tag = "TestManualRelease1"};

    ASSERT_TRUE(service->openSession(tag1, &session1).isOk());
    ASSERT_TRUE(service->openSession(tag2, &session2).isOk());
    ASSERT_TRUE(service->openSession(tag3, &session3).isOk());

    // Session 1 acquires with 0 duration (manual release required)
    ASSERT_TRUE(session1->acquire("cpu_base_highest", 0).isOk());
    // Session 2 acquires for 1000ms (auto release)
    ASSERT_TRUE(session2->acquire("cpu_base_highest", 1000).isOk());
    // Session 3 acquires for 0ms (manual release)
    ASSERT_TRUE(session3->acquire("cpu_base_highest", 0).isOk());

    std::this_thread::sleep_for(100ms);
    ASSERT_TRUE(readValue(cpu0_min_freq_path, new_freq));
    ASSERT_EQ(new_freq, cpu0_info_max_freq); // Should be boosted

    // Wait 1200ms. Session 1's lock expires, but session 1's is still active.
    std::this_thread::sleep_for(1500ms);
    std::string midway_freq;
    ASSERT_TRUE(readValue(cpu0_min_freq_path, midway_freq));
    ASSERT_EQ(cpu0_info_max_freq, midway_freq); // Should still be boosted due to session 1

    // Manually release session 3
    ASSERT_TRUE(session3->release("cpu_base_highest").isOk());
    std::this_thread::sleep_for(100ms);
    std::string freq3;
    ASSERT_TRUE(readValue(cpu0_min_freq_path, freq3));
    ASSERT_EQ(cpu0_info_max_freq, freq3); // Should still be boosted due to session 1

    // Manually release session 1, the last session, the frequency should be restored
    ASSERT_TRUE(session1->release("cpu_base_highest").isOk());
    std::this_thread::sleep_for(100ms);
    std::string final_freq;
    ASSERT_TRUE(readValue(cpu0_min_freq_path, final_freq));
    ASSERT_NE(cpu0_info_max_freq, final_freq); // Should be restored

    session1->close();
    session2->close();
    session3->close();
}

TEST_F(MagicBoostHalTest, AcquireWithInvalidDuration) {
    std::shared_ptr<IBoostSession> session;
    BoostSessionTag tag = {.pid = getpid(), .tid = 123, .tag = "TestInvalidDuration"};
    ASSERT_TRUE(service->openSession(tag, &session).isOk());
    
    // Acquire with negative duration should be ignored.
    // We can't easily verify this without inspecting logs, but we can ensure it doesn't crash.
    ASSERT_TRUE(session->acquire("cpu_base_highest", -100).isOk());

    ASSERT_TRUE(session->close().isOk());
}

TEST_F(MagicBoostHalTest, AcquireWithZeroDuration) {
    std::shared_ptr<IBoostSession> session;
    BoostSessionTag tag = {.pid = getpid(), .tid = 123, .tag = "TestZeroDuration"};
    ASSERT_TRUE(service->openSession(tag, &session).isOk());

    // Acquire with 0 duration (indefinite)
    ASSERT_TRUE(session->acquire("cpu_base_highest", 0).isOk());
    std::this_thread::sleep_for(100ms);

    std::string new_freq;
    ASSERT_TRUE(readValue(cpu0_min_freq_path, new_freq));
    ASSERT_EQ(new_freq, cpu0_info_max_freq);

    // Sleep for a long time, value should not be restored
    std::this_thread::sleep_for(1500ms);
    std::string midway_freq;
    ASSERT_TRUE(readValue(cpu0_min_freq_path, midway_freq));
    ASSERT_EQ(new_freq, midway_freq);

    // Must be manually released
    ASSERT_TRUE(session->release("cpu_base_highest").isOk());
    std::this_thread::sleep_for(100ms);
    std::string final_freq;
    ASSERT_TRUE(readValue(cpu0_min_freq_path, final_freq));
    ASSERT_NE(final_freq, cpu0_info_max_freq);

    ASSERT_TRUE(session->close().isOk());
}


int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    ABinderProcess_setThreadPoolMaxThreadCount(4);
    ABinderProcess_startThreadPool();
    return RUN_ALL_TESTS();
} 