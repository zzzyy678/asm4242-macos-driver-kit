![ASM4242CM · macOS x86_64 · USB4 存储与雷雳网桥](docs/assets/asm4242.svg)

**简体中文** · [English](README.en.md)　｜　[平台要求](profiles/README.md) · [实现原理](docs/ARCHITECTURE.md) · [实测记录](docs/VALIDATION.md) · [构建与校验](docs/RELEASE.md)

# ASM4242CM

> **0.4.8d7 研究预发布版已通过一次带盘热重启。** 2 号口接着一块 USB4 NVMe 盘，两个卷保持挂载，直接正常重启。系统自动接管控制器，重新挂载两卷，端口与设备均显示 **40 Gb/s**。带盘启动后的重插、双盘启动和冷启动仍待实测。[查看验证记录](docs/VALIDATION.md#warm048)

让 x86 macOS 通过系统自带的雷雳栈使用 ASMedia ASM4242。接入 USB4 NVMe 硬盘盒后，可以在「系统信息 → 雷雳/USB4」查看设备。直连另一台 Mac 时，可以在「网络 → 雷雳网桥」使用系统接口。USB 3 设备继续走独立的 xHCI 路径。

> [!WARNING]
> **0.4.8d7 为未签名研究预发布版。** 目前只在一台运行 macOS Tahoe 25G241 的参考机上实测过，包含一次 2 号口保持单盘连接的正常热重启。带盘冷启动、重启后重插、双盘预接和持续吞吐尚未验证。固件、资源分配或内核布局差异可能导致卡启动、冻屏或数据丢失。请保留独立启动介质，不要在唯一系统或生产环境中安装。

[下载 0.4.8d7 驱动与 SHA-256](https://github.com/zzzyy678/asm4242-macos-driver-kit/releases/tag/v0.4.8d7) · [核验安装包](docs/RELEASE.md) · [检查启动与带盘恢复](docs/OPENCORE.md#startup048)

## 0.4.7 历史功能 · USB4 存储和雷雳网桥同时在线

[双口实测](docs/VALIDATION.md#coexist047)中，硬盘走原生 PCIe，网桥与另一台 Mac 直连。交换两个口的用途后，系统仍同时显示两个 **40 Gb/s**。两个口分别重插硬盘后，两个卷均再次挂载。网桥换口重连后，原有磁盘和卷的设备标识保持不变。

- **自动启动**　OpenCore 加载单个 **`ASM4242CM.kext`**，内含 UXHC 映射。空口检查通过后，驱动延迟唤醒控制器。等[两个口就绪](docs/OPENCORE.md#startup047)，再逐个接入设备。此限制适用于 v0.4.7 下载包。
- **匹配范围**　分别核对各口的路由、设备身份、PCIe 拓扑或网络协议。无需预填硬盘盒 UID，也不按外设型号设置白名单。主机仍限参考平台。
- **接线**　双 USB4 存储和双路雷雳网络只做过[离线验证](docs/VALIDATION.md#offline047)。若两端各自将两个口加入同一网桥，两台电脑之间只接一根线，以免形成环路。
- **传输限制**　网桥短测未覆盖此前[约 4,100 项的发送停顿](docs/VALIDATION.md#bridge044)。尚无证据表明停顿已解决，请避免持续传输。

**[OpenCore 配置与升级步骤](docs/OPENCORE.md)**　保留一处 U4UP 属性和一条 PCIe 分配规则。首次配置可用离线工具从对应系统的本地副本生成。旧版单独的 UXHC 映射需停用，AMD 蓝牙映射保持不变。

## 从这里开始

| 目的 | 入口 |
|---|---|
| 判断硬件是否匹配 | [参考板与 PCIe 前提](profiles/README.md) · [兼容范围与恢复](docs/COMPATIBILITY.md) |
| 查看驱动如何工作 | [三条数据路径](docs/ARCHITECTURE.md) · [代码导航](src/README.md) |
| 复核实验结果 | [双口热插与顺序读写](docs/STORAGE.md) · [网桥短测与已知停顿](docs/VALIDATION.md) |
| 构建和检查代码 | [离线构建](docs/RELEASE.md) · [贡献与问题反馈](CONTRIBUTING.md) · [版本记录](CHANGELOG.md) |

## 参考平台实测

| 功能 | 观察结果 | 版本与范围 |
|---|---|---|
| 带盘热重启 | Apple 原生控制器、两个下行适配器及一个上行适配器就绪。两卷自动挂载，读写错误及重试均为零 | 0.4.8d7 · 1 号口空闲，2 号口单盘 |
| 单包启动 | 两个 Apple 下行适配器就绪，UXHC 四个端口出现，蓝牙 HS07 可见 | 0.4.7 · 历史版本，空口启动，原有 U4UP 资源配置 |
| 双口混合接入 | 硬盘、网桥各协商 **40 Gb/s**，两卷目录可读。6 轮网桥小包检查，每方向 **18/18** | 0.4.7 · 1 轮单网桥，5 轮混合接线，监控有[短时缺口](docs/VALIDATION.md#coexist047) |
| 双口同时连接 | 2 号口 USB4 首次和重插均协商 **40 Gb/s**、两卷自动挂载。1 号口 USB 3 协商 **10 Gb/s**，另有五卷挂载 | 0.4.0 · 七个卷同时在线 |
| USB4 存储 | 两口分别协商 **40 Gb/s**。同口重插后，NTFS 只读卷和 exFAT 可写卷均自动挂载 | 0.3.18 · 同一只硬盘盒，分开测试 |
| NVMe 顺序读写 | **读 2,975.23 MB/s** · **写 2,426.75 MB/s** | 0.3.18 · 1 号口，exFAT，每方向 6 GiB，写入含刷盘 |
| 雷雳网桥 | 2 号口协商 **40 Gb/s**。发往 Air **99.90 Mb/s**，反向 **113.15 Mb/s** | 0.4.3 · TCP 每方向 64 KiB，各约 5 毫秒，未测持续吞吐 |
| 雷雳网桥 | 2 号口协商 **40 Gb/s**。发往 Air **100.35 Mb/s**，反向 **110.45 Mb/s** | 0.4.2 历史短测 · 首次连接，TCP 每方向 64 KiB |
| 雷雳网桥 | 2 号口协商 **40 Gb/s**。发往 Air **123.57 Mb/s**，反向 **126.89 Mb/s** | 0.4.1 · 首次连接，每方向 512 KiB，申请 16 KiB 发送缓冲 |
| USB 3 与供电 | 两口均有读盘记录。连接 MacBook Air 时显示正在充电 | USB 3 来自早期测试。0.3.17 未测充电功率 |
| 蓝牙 | 单独修正 XH00 端口映射后，HS07 恢复，蓝牙设备可连接 | 与 ASM4242CM 分开配置 |

**40 Gb/s 表示链路协商速率。** 0.4.1 开启聚合时发送计数停在 4,100 项，[关闭聚合](docs/VALIDATION.md#bridge041-legacy)时停在 4,099 项。两次最后一批都只发了一个 256 字节的 UDP 报文，对端均未在测试窗口内收到。详见[实测记录](docs/VALIDATION.md#bridge041)和[只读诊断](docs/VALIDATION.md#bridge-diagnostics)。

## 工作原理

1. **预留 PCIe 资源。** 启动阶段由参考平台的 OpenCore 配置为 U4UP 预留资源。驱动核对固件和总线窗口。0.4.8d7 还会在设备树和服务树中[核对开机时已经存在的 PCIe 隧道](docs/ARCHITECTURE.md#boot048)，身份和拓扑稳定后再交给 Apple 驱动。
2. **接入系统雷雳栈。** 硬件抽象层处理 NHI 寄存器和完成通知，通过 `linkDetails` 公布双通道上限。Apple 的控制器管理连接、PCIe 隧道与雷雳网络协议。
3. **空口启动后的同口重插。** 旧设备退出后，核对硬盘盒身份、桥状态和队列。只有目标桥仍禁用链路且多轮读数一致，才清除 Link Disable 位并回读，随后由系统重新枚举 NVMe。

## 离线验证

在 macOS 上准备 Xcode Command Line Tools、Python 3.9+ 和含内核头文件的 macOS 26.5 SDK。在仓库根目录运行以下命令。

```sh
make check
```

交叉编译 x86_64，检查导入符号并运行 3,609 组集成场景、65 项 Python 单元测试、身份校验和历史测速复算。模拟器与[双路队列诊断](tools/dual_status.py)的结果交叉核对。可在 Apple Silicon 上运行。全程不加载驱动、不访问 EFI、不对磁盘测速。

### 编译驱动

`ASM4242CM.kext` · `dev.zzzyy678.ASM4242CM` · x86_64 · [校验包和构建说明](docs/RELEASE.md)

运行 `make kext` 即可生成单包和 SHA-256 校验文件。仍要求参考平台的 ACPI 路径、设备能力、PCIe 窗口和系统构建。完整 EFI、真实标识、Apple 驱动和固件均未随附。

---

项目原创内容采用 [MIT 许可证](LICENSE)。第三方材料的边界见 [NOTICE](NOTICE.md)。本项目与 Apple、ASMedia 无隶属关系。
