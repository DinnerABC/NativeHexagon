# NativeHexagon

**在 UniXNU 上，让原生 Core ML 应用通过虚拟 Apple Neural Engine 接口调用高通 Hexagon。**

NativeHexagon 从 [Y700 的 R175m 版本](https://github.com/PiPiGaui/UniXNU-baldur/tree/c6d5e64be9fa943d23234dba99f59416b5966436) 独立出来。目标是让不同骁龙设备共用模型解析、图调度和算子代码。首版保留原文件名、许可标记和接口，方便与[真机验证记录](https://github.com/PiPiGaui/UniXNU-baldur/blob/c6d5e64be9fa943d23234dba99f59416b5966436/records/2026-12-27-r175m.md)逐项对照。

## 一次推理经过哪些组件

1. Core ML 选择 ANE 时，系统的私有虚拟客户端向 [BaldurVirtAne](package/BaldurANE/BaldurVirtAne.cpp) 提交请求。该接口已在 macOS 27.3 上验证，其他系统版本需要核对协议。
2. [baldur-aned](package/BaldurANE/baldur_aned.mm) 解析 MIL、选择模型函数、安排算子，并通过 IOSurface 传递输入和输出。
3. [libcdsprpc](scripts/libcdsprpc.c) 通过设备的 CDSP 服务调用 [Hexagon 算子](package/BaldurHTP)。完整模型仍可能同时使用 CPU 和 HTP。

## 硬件支持

| Hexagon 架构 | 当前验证范围 |
| --- | --- |
| v81 | Y700 第五代 SM8850P 已在 R175m 上验证默认 MLModel、HTP 执行和空闲释放 |
| v68、v69、v73、v75、v79 | 分别指定编译目标后，单线程算子和入口通过交叉编译、链接与 ELF 布局检查，尚未实机验证 |

当前构建脚本、DSP 能力报告和守护进程仍指定 v81。后续需要让三者按设备查询结果选择匹配的模块。各设备仓库负责固件加载、CDSP 启动、SMMU 映射和 XNU 集成，Y700 的实现见 [BaldurCdsp](https://github.com/PiPiGaui/UniXNU-baldur/tree/c6d5e64be9fa943d23234dba99f59416b5966436/package/BaldurCdsp)。

## 构建

在装有 Xcode 命令行工具的 Apple Silicon Mac 上，从仓库根目录构建用户态组件。

```sh
sh scripts/build-baldur-ane-daemon.sh
sh scripts/build-baldur-cdsp-userspace.sh
```

使用支持 Hexagon 的 LLVM 构建单线程 v81 模块。工具不在 PATH 时，通过 `HEXAGON_CLANG`、`HEXAGON_LD` 和 `LLVM_READELF` 指定路径。

```sh
BH_WORKERS=1 sh scripts/build-baldur-htp.sh
```

产物写入 `out/`。多线程构建需要额外设置 `QURT_INCLUDE`，可通过 `BH_WORKERS` 指定线程数。SDK、专有固件和模型均由使用者在本地提供。
