![ASM4242CM · macOS x86_64 · USB4 存储与雷雳网桥](docs/assets/asm4242.svg)

**简体中文** · [English](README.en.md)　｜　[平台要求](profiles/README.md) · [实现原理](docs/ARCHITECTURE.md) · [实测记录](docs/VALIDATION.md) · [构建与校验](docs/RELEASE.md)

# ASM4242CM

让 x86_64 macOS 通过系统自带的雷雳栈使用 ASMedia ASM4242。USB4 NVMe 存储通过 PCIe 隧道接入，另一台 Mac 可使用系统的雷雳网桥，USB 3 设备继续走独立的 xHCI 路径。

**[下载 0.4.8d10 驱动 ZIP](https://github.com/zzzyy678/asm4242-macos-driver-kit/releases/download/v0.4.8d10/ASM4242CM-0.4.8d10-x86_64.zip)** · [SHA-256](https://github.com/zzzyy678/asm4242-macos-driver-kit/releases/download/v0.4.8d10/ASM4242CM-0.4.8d10-x86_64.zip.sha256) · [发布说明](https://github.com/zzzyy678/asm4242-macos-driver-kit/releases/tag/v0.4.8d10) · [OpenCore 配置与升级](docs/OPENCORE.md)

> [!WARNING]
> **未签名研究版。** 实机验证限于 X870-I 参考拓扑、MacPro7,1 机型标识和 x86_64 macOS Tahoe 25G241。固件、PCIe 资源分配或内核布局差异可能导致卡启动、冻屏或数据丢失。请备份数据和 EFI，保留独立启动介质，避免在生产系统上使用。

**开发版 0.4.9d3** 将驱动和配套 PCIe 规则的加载范围放宽至 **macOS 26.x（Darwin 25.x）**。已有配置需[同步更新两个条目](docs/OPENCORE.md#tahoe049)。其他小版本的内核布局和雷雳服务仍待验证。

支持[跨主板只读检测和采集](docs/OPENCORE.md#discover049)，无需安装驱动。在目标机的源码目录运行 `python3 -B tools/topology.py`，查找本机 ASM4242 上行桥的 OpenCore 路径和两口的 PCIe 资源。双口空闲时可用 [capture_board.py](tools/capture_board.py) 生成候选资料，供离线复核。开发版尚未上机，自动接管仅对 X870-I 参考布局开放。

## 0.4.8d10 修复带盘热重启后的 USB 3 回落

此前硬盘接着开机时两个卷可以正常挂载，安全弹出再插回后却可能长时间等待，最终通过 USB 3 挂载。新版在确认旧设备退出后重新检查目标口，恢复链路时保留系统的 L1 节能设置。

[实机验证](docs/VALIDATION.md#l1048)从 2 号口一块 USB4 NVMe 盘、两个卷均已挂载开始。直接正常重启后，连续两次安全弹出、物理拔线并插回原口。两次均恢复原生 PCIe，设备与端口均协商 **40 Gb/s**，从首次检测到设备至两卷挂载均约 **2.9 秒**。读写错误和重试均为零。未测持续吞吐。

- **判断连接方式**　在「系统信息 → 雷雳/USB4」查看设备和当前速率，在磁盘工具核对磁盘协议为 PCI-Express。只看卷是否出现无法区分 USB4 和 USB 3。
- **已通过 USB 3 挂载**　重启后仍可能保持 USB 3。驱动不会强制断开在线磁盘。需要重新接入时，先安全弹出整块盘的所有卷。弹出失败请勿拔线。
- **实测边界**　本版的带盘热重启只实测了 2 号口单盘。1 号口预接和双盘重插仍只有模拟结果。

## 安装与启动

1. 核对[参考平台](profiles/README.md)和[驱动摘要](docs/RELEASE.md)。OpenCore 只加载一份 `ASM4242CM.kext`，其中已包含 UXHC 端口映射。
2. 按[配置指南](docs/OPENCORE.md)确认 U4UP 属性及配套的 16 MiB PCIe 分配规则。已有两项且验证通过时可沿用。停用重复的 UXHC 映射，保留 AMD XH00 蓝牙映射。
3. 初次配置时让两个口保持空闲，等[控制器就绪](docs/OPENCORE.md#startup047)后逐个接入设备。已有带盘启动配置可按[重插检查](docs/OPENCORE.md#startup048)核对实际通路。

## 双口与雷雳网桥

[0.4.7 的双口实测](docs/VALIDATION.md#coexist047)覆盖一块 USB4 盘和一条雷雳网桥。交换插口后，两个口仍各协商 40 Gb/s。驱动按各口的路由、身份和拓扑检查设备，无需预填硬盘盒 UID。双盘和双网络对端目前只有[离线验证](docs/VALIDATION.md#offline047)。

两个口都加入同一网桥时，两台电脑之间只接一根线，以免形成环路。网桥仍有[发送约 4,100 项后停顿](docs/VALIDATION.md#bridge044)的记录。此次修复针对存储，网桥请避免持续传输。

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
| 带盘热重启后重插 | 连续两轮恢复原生 NVMe 和原有两卷，设备与端口均为 **40 Gb/s**，存储错误和重试均为零 | 0.4.8d10 · 一次热重启，2 号口单盘，未测吞吐 |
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

1. **预留 PCIe 资源。** 启动阶段由参考平台的 OpenCore 配置为 U4UP 预留资源。驱动核对固件和总线窗口。带盘启动时，驱动还会在设备树和服务树中[核对开机时已经存在的 PCIe 隧道](docs/ARCHITECTURE.md#boot048)，身份和拓扑稳定后再交给 Apple 驱动。
2. **接入系统雷雳栈。** 硬件抽象层处理 NHI 寄存器和完成通知，通过 `linkDetails` 公布双通道上限。Apple 的控制器管理连接、PCIe 隧道与雷雳网络协议。
3. **同口重插。** 旧设备退出后，核对设备身份、桥状态和队列。只有目标桥仍禁用链路且多轮读数一致，才清除 Link Disable 位并回读。0.4.8d10 还会核对并保留系统已启用的 L1 节能位。随后由系统重新枚举 NVMe。

## 离线验证

在 macOS 上准备 Xcode Command Line Tools、Python 3.9+ 和含内核头文件的 macOS 26.5 SDK。在仓库根目录运行以下命令。

```sh
make check
```

交叉编译 x86_64，检查导入符号并运行 3,610 组集成场景、90 组带盘重插模拟、100 项 Python 单元测试、[第二套主板模拟](docs/VALIDATION.md#profile049)、身份校验和历史测速复算。模拟器与[双路队列诊断](tools/dual_status.py)的结果交叉核对。可在 Apple Silicon 上运行。全程不加载驱动、不访问 EFI、不对磁盘测速。

### 编译驱动

**当前源码 0.4.9d3** · `ASM4242CM.kext` · `dev.zzzyy678.ASM4242CM` · x86_64 · [发布版 0.4.8d10 校验与构建](docs/RELEASE.md)

运行 `make kext` 即可生成单包和 SHA-256 校验文件。仍要求参考平台的 ACPI 路径、设备能力、PCIe 窗口和系统构建。完整 EFI、真实标识、Apple 驱动和固件均未随附。

---

项目原创内容采用 [MIT 许可证](LICENSE)。第三方材料的边界见 [NOTICE](NOTICE.md)。本项目与 Apple、ASMedia 无隶属关系。
