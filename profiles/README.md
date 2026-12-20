# 参考平台与外部依赖

| 项目 | 参考值 |
|---|---|
| 系统 | x86_64，macOS Tahoe 25G241，Darwin 25.6.0，MacPro7,1 机型标识 |
| 主板与控制器 | X870-I 平台，ASMedia 1b21:2421 上行，1b21:2423 下行，1b21:2425 NHI，1b21:2426 xHCI |
| 外口 | U4P0 和 U4P1。USB 走 U4P2，NHI 走 U4P3 |
| 外置存储 | USB4 NVMe 硬盘盒搭载 512 GB SSD，另测一只 USB 3 硬盘盒 |
| 对端 | MacBook Air，使用系统雷雳网桥 |

开发版 0.4.9d3 的[加载范围](../docs/OPENCORE.md#tahoe049)为 x86_64 macOS 26.x。表中列出早期实测环境，换系统构建后仍需复核内核组件。

## 0.4.9d2 起的板级资料

[X870-I.json](X870-I.json) 是当前唯一经过审核的参考布局。构建脚本通过 [board_profile.py](../tools/board_profile.py) 验证内容摘要、地址范围、父子窗口和同级冲突，在临时目录生成 `Board049.hpp`。同一份描述也提供 OpenCore 上行桥路径。刷新源码清单不会批准新的固件配置。

- `uid` 是 PCI 根 UID，`root_location` 是注册表根节点的位置，`bus` 是起始总线。三者独立核对。
- `bridges` 先列出从根到 ASM4242 上行桥的一至四跳，再按设备号列出四个下行桥。每行依次为 ACPI 名、厂商与设备 ID、设备号、功能号、次级和末级总线号、普通内存偏移与大小、可预取内存偏移与大小、I/O 基址与长度。内存以 MiB 为单位，相对 `mmio` 和 `prefetch` 计算。I/O 以字节为单位。地址字符串使用十六进制。
- `capabilities` 按桥、xHCI、NHI 排列。每行是 PCI Express、设备、链路、插槽四项能力。
- `bar_offsets` 的第一组为 xHCI 的一个 BAR，第二组为 NHI 的两个 BAR。每项表示相对各自内部桥普通内存窗口起点的字节偏移，使用十六进制字符串。允许间隔，检查对齐、越界和重叠。
- `usb.model` 指定机型标识。`usb.ports` 的四行分别记录端口标签、端口号、连接器类型。两个 SS/HS 配对各自的类型须一致。构建时生成 UXHC 映射，并与下方的独立样本比对。
- `firmware`、`nhi`、`placeholders` 描述固件入口、NHI 和空口占位节点。其他机型需要单独核对固件协议、USB 布线与映射、PCIe 预留和启动时序。主板名、设备 ID 或路径一致都无法独立证明兼容。

要核对其他机器，请先运行[只读检测和采集](../docs/OPENCORE.md#discover049)。采集结果中的 `firmware` 和 `usb` 均为 `null`，不会继承参考板设置。`mmio_limit` 与 `prefetch_limit` 仅记录本次观察到的最上级桥窗口末端（起点加长度），无法推算整机的可用余量。[两跳模拟](../tests/test_other049.cpp)不带固件入口，仅供宿主测试。原始 IORegistry 和 EFI 含机器专属信息，请保存在仓库忽略的 `local/` 中。

## 启动前提

首次配置时保持两个口空闲。按[就绪检查](../docs/OPENCORE.md#startup047)确认控制器接管后再逐个接入设备。0.4.8d10 的[带盘热重启与重插](../docs/VALIDATION.md#l1048)实测覆盖 2 号口单盘。0.4.7 的[混合接入实测](../docs/VALIDATION.md#coexist047)采用空口启动，随后接入一只 USB4 硬盘盒和一台网络对端。

实机使用 OpenCore，在 U4UP 单一根节点标记 `ASM4242-Root016`，配合该构建专用的 IOPCIFamily 资源分配调整。根请求上限为 16 MiB。实际分给每个外口的普通内存窗口为 4 MiB、可预取窗口为 8 MiB。参考拓扑下 U4P0 的总线范围为 191–255，U4P1 为 126–190。详细约束在 [PortBudget036.hpp](../src/PortBudget036.hpp)。

该策略影响启动期资源分配，也可能影响同一系统的其他热插桥、显卡和存储。历史上给两个外口直接添加 PCI-Thunderbolt 属性的试验曾卡在启动进度条。请勿将它用作替代方案。按 [OpenCore 单包指南](../docs/OPENCORE.md) 使用对应系统组件在本地生成规则。仓库不附带完整 EFI。

[USBMap-UXHC.kext](USBMap-UXHC.kext/Contents/Info.plist) 是参考板端口映射的无可执行文件示例。0.4.0 把映射内容并入 `ASM4242CM.kext`，此目录仅保留离线比对样本，不应再独立加载。它将 SS01、SS02 映射到 1、2，HS01、HS02 映射到 3、4，USB 连接器类型为 10。与 USB4 PCIe 路由分开核对，避免与已有端口映射重复加载。

[imports-25G241.txt](imports-25G241.txt) 是参考构建的未定义外部符号清单，用于发现链接依赖变化。它无法证明运行时类布局、方法槽或电源时序兼容。

## XH00 蓝牙端口修正

参考板的蓝牙模块 0489:e13a 挂在 AMD 1022:43fc 的 XH00 下，与 ASMedia UXHC 分开。PCIe 资源分配变化后，XH00 的总线位置由 111:0:0 变为 119:0:0。旧 USBPorts.kext 的 MacPro7,1-XH00 匹配失败，原有 18 口映射没有应用，蓝牙使用的 HS07 未发布。

[map079.py](../tools/map079.py) 仅修改参考副本的 IOParentMatch / IOPropertyMatch，将 pcidebug 换为固定的 acpi-path。HS07 仍是端口 13，UsbConnector 仍为 255。端口定义和其他 personality 不变。映射与 0.3.18 的 PCIe 链路修复互相独立。

工具仅接受匹配已知 SHA-256 的原始 plist，输出必须是新文件。可用 `python3 -B tools/map079.py local/usb-original.plist local/usb-fixed.plist` 在本地副本上核对差异。脚本不访问 EFI 或重启机器。原始文件和完整 USBPorts.kext 不随仓库提供。其他主板请根据实际 ACPI 路径和端口布局另行核对。曾有恢复端口后 USB 控制器反复复位的历史记录，需保留备用启动方式。
