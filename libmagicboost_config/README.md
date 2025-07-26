# Magic Boost 配置库

该库为瑞芯微（Rockchip）平台的 Magic Boost 服务提供了一个配置解析和管理模块。它被设计成一个独立的静态库，以便于集成。

## 功能特性

- 解析 `magic_boost.json` 文件以加载硬件和性能模式配置。
- 通过 sysfs 发现可用的硬件集群（如 CPU、GPU 等）。
- 提供简单的 C++ API 来查询可用的性能模式。
- 包含一个测试程序以验证功能。

## 目录结构

```
libmagicboost_config/
├── Android.bp               # 用于编译库和测试程序的构建脚本
├── MagicBoostConfig.cpp     # 配置解析器的源文件
├── include/
│   └── MagicBoostConfig.h   # 公共头文件
└── test/
    ├── test.cpp             # 测试程序的源代码
    └── magic_boost.json     # 用于测试的配置文件示例
```

## 如何编译和测试

1.  **编译库和测试程序**：
    ```bash
    # 在 Android 源码根目录执行
    mma
    ```

2.  **运行测试程序**：
    将测试程序和配置文件推送到您的设备上并运行。
    ```bash
    # 推送测试程序
    adb push $OUT/vendor/bin/native/magicboost_config_test /data/local/tmp
    # 推送配置文件示例
    adb push vendor/rockchip/hardware/interfaces/power/libmagicboost_config/test/magic_boost.json /data/local/tmp
    # 运行测试
    adb shell /data/local/tmp/magicboost_config_test
    ```

## 如何使用

要在您自己的服务中使用此库：

1.  在您的 `Android.bp` 文件中，将 `libmagicboost_config` 添加到 `static_libs`。
2.  包含头文件：`#include <MagicBoostConfig.h>`。
3.  创建 `rockchip::power::MagicBoostConfig` 类的实例。

**`Android.bp` 示例:**

```
cc_binary {
    name: "my_service",
    // ...
    static_libs: [
        "libmagicboost_config",
        // ...
    ],
    // ...
}
```

**C++ 代码示例:**

```cpp
#include <MagicBoostConfig.h>

void MyService::onStart() {
    auto config = std::make_unique<rockchip::power::MagicBoostConfig>();
    if (config->isProfileSupport("gaming")) {
        // ...
    }
}
``` 