#include <gtest/gtest.h>
#include <android/binder_manager.h>
#include <aidl/rockchip/hardware/power/IMagicBoost.h>
#include <aidl/rockchip/hardware/power/IBoostSession.h>
#include <aidl/rockchip/hardware/power/BoostSessionTag.h>

using aidl::rockchip::hardware::power::IMagicBoost;
using aidl::rockchip::hardware::power::IBoostSession;
using aidl::rockchip::hardware::power::BoostSessionTag;
using ndk::SpAIBinder;

class MagicBoostHalTest : public ::testing::Test {
public:
    void SetUp() override {
        const std::string instance = std::string() + IMagicBoost::descriptor + "/default";
        service = IMagicBoost::fromBinder(SpAIBinder(AServiceManager_getService(instance.c_str())));
        ASSERT_NE(service, nullptr);
    }

    std::shared_ptr<IMagicBoost> service;
};

TEST_F(MagicBoostHalTest, GetService) {
    ASSERT_NE(service, nullptr);
}

TEST_F(MagicBoostHalTest, IsProfileSupported) {
    bool supported = false;
    auto status = service->isProfileSupported("test", &supported);
    ASSERT_TRUE(status.isOk());
    ASSERT_TRUE(supported);
}

TEST_F(MagicBoostHalTest, OpenSession) {
    BoostSessionTag tag;
    tag.pid = 1;
    tag.tid = 2;
    std::shared_ptr<IBoostSession> session;
    auto status = service->openSession(tag, &session);
    ASSERT_TRUE(status.isOk());
    ASSERT_NE(session, nullptr);
}

TEST_F(MagicBoostHalTest, GlobalBoost) {
    auto status = service->enableBoostGlobal(true);
    ASSERT_TRUE(status.isOk());
    status = service->enableBoostGlobal(false);
    ASSERT_TRUE(status.isOk());
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
} 