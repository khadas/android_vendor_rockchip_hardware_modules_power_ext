# Rockchip 电源扩展接口

该仓库包含 Rockchip 电源扩展接口的实现，用于 Android，通过 Android 硬件抽象层 (HAL) 提供增强的电源管理功能。

## 概述

电源扩展接口提供了标准 Android 电源 HAL 之外的额外电源管理功能。它包括：

1. **Magic Boost** - 扩展的电源接口，可以使特定任务申请不同场景的加速
2. **电源提示会话** - 针对不同应用场景的增强型电源提示处理
3. **加速会话** - 用于应用程序性能优化的专用加速功能

## 目录结构

- `configs/` - 配置文件，包括一些默认的 profile，能够通过配置选择加速参数。
- `default/` -  扩展部分接口的默认实现，包含 BoostSession 和 MagicBoost 类，这部分默认的 AOSP 不会调用到，给 RK 上层增加的服务调用。
- `libmagicboost_manager/` - 管理魔法加速功能的核心库
- `power_ext/` - AOSP Power aidl 的默认实现，会将 MagicBoost 扩展作为 power aidl 的插件注册到系统。通过 libmagicboost_manager 去管理控制所有硬件节点。
- `vts/` - VTS（供应商测试套件）测试，用于验证实现

## 核心组件

### Magic Boost
提供了一种机制，可以为特定任务临时提升设备性能。它通过以下方式实现：
- `MagicBoost.h/cpp` - 默认服务中的核心实现
- `MagicBoostManager.h/cpp` - 用于管理加速状态和参数的库
- `magic_boost.json` - 定义加速参数的配置文件

### 电源扩展
Power AIDL 的主要实现包括：
- `Power.h/cpp` - 主电源 HAL 扩展实现
- `PowerHintSession.h/cpp` - 增强的电源提示会话处理

### 加速会话
专用的加速功能在以下文件中实现：
- `BoostSession.h/cpp` - 加速会话管理

## 构建

该模块作为 Android 构建系统的一部分，使用每个目录中的 Android.bp 文件进行构建。

## 测试

在 `vts/` 目录中有 VTS 测试，可用于验证电源扩展接口的正确实现。

## 调试

在 adb 中执行以下命令, 带 debug 参数时，会打开 log 调试开关。
```bash
adb shell dumpsys android.hardware.power.IPower/default [debug]
```

## 配置

`configs/` 目录中的 `magic_boost.json` 文件定义了魔法加速功能的参数。可以根据设备特定要求自定义此文件。

## 实现细节

该实现遵循 Android 的 AIDL（Android 接口定义语言）来实现电源扩展接口，提供了一种标准化的方法，使 Android 框架可以访问 Rockchip 特定的电源管理功能。
