# OpenCore 单包配置 · 0.4.x

[首页](../README.md) · [兼容与恢复](COMPATIBILITY.md) · [编译与包校验](RELEASE.md) · [平台资料](../profiles/README.md)

0.4.0 把 UXHC 的四个 USB 端口并入 `ASM4242CM.kext`。本项目只需在 `Kernel → Add` 启用这一个 kext。PCIe 空间必须在驱动匹配之前预留，因此仍需一处设备属性和一条配套的内核配置规则。

> [!WARNING]
> 适用于已核实的 X870-I 参考拓扑、`MacPro7,1`、x86_64 macOS Tahoe 26.x。此前仅在 **25G241** 上实测。PCIe 分配会影响其他桥、显卡和存储，可能导致卡启动、冻屏或磁盘错误。请先确认独立备用 EFI 能够启动，并备份当前完整 EFI 和磁盘数据。请勿在唯一可启动的系统上试验。

<a id="tahoe049"></a>

## 开发版 0.4.9d3 的 macOS 26.x 配置

OpenCore 按 Darwin 内核版本筛选条目。macOS 26.x 对应 Darwin 25.x，`Kernel → Add` 中的 `ASM4242CM.kext` 和 `Kernel → Patch` 中的 ASM4242 资源规则均使用 `MinKernel = 25.0.0`、`MaxKernel = 25.99.99`。仅替换 kext 会保留旧配置的版本限制。按[第 2 节](#prepare049)生成并检查配置副本。不要扩大其他规则的范围。

下方命令使用开发版源码。已发布的 v0.4.8d10 及其配置工具保持原样，复建或沿用旧版时请使用[该标签的指南](https://github.com/zzzyy678/asm4242-macos-driver-kit/blob/v0.4.8d10/docs/OPENCORE.md)。

## 从旧版迁移到 0.4.8d10

1. 从 [v0.4.8d10 Release](https://github.com/zzzyy678/asm4242-macos-driver-kit/releases/tag/v0.4.8d10) 下载并[校验](RELEASE.md)未签名的驱动。备份整套 EFI，替换原来的 `ASM4242CM.kext`，保留一份启用的条目。
2. 沿用已验证的 U4UP 属性、配套 PCIe 资源规则和原启动参数。按第 3 节核对独立 UXHC 映射与通用匹配项均已停用，保留 XH00 映射。
3. 首次配置时空口启动，按[第 5 节](#startup047)检查控制器。带盘重启后按[第 6 节](#startup048)核对协议和挂载。参考机上的[两次重插](VALIDATION.md#l1048)均从原生 USB4 状态开始。

## 1. 确认适用范围

- 在目标机用 `sw_vers -productVersion` 核对 `26.x`，用 `uname -r` 核对 `25.x`，用 `uname -m` 核对 `x86_64`。可用 `sw_vers -buildVersion` 记录构建号。工具不再要求 `--build`，保留此参数时接受 26 系列构建号。系统更新后请用目标系统的 `--collection` 重新检查。仅凭版本号无法确认内核组件兼容。
- 确认 ASM4242 上行桥为 `1b21:2421`。参考机的路径是 `GPP7 → UP00 → DP00 → U4UP`，下面有 `U4P0…U4P3`。参考地址和资源见 [X870-I.json](../profiles/X870-I.json)。更换主板、插槽或固件配置后重新核对。
- 参考环境已有其他 IOPCIFamily 规则，其中两条的版本范围覆盖 Darwin 25.6.0。本页描述在原基础上的增量。其他规则的必要性尚未逐条验证。请勿直接复制另一台机器的全部 EFI。
- 配置工具仅处理 `PlatformInfo → Automatic = true`、`Generic → SystemProductName = MacPro7,1`、`Vault = Optional` 且 `DeviceProperties → Delete` 为空的 XML 副本。不符合时停止。不要为通过检查更换机型、关闭 Vault 或删除现有规则。

<a id="discover049"></a>

### 在其他电脑上查找实际路径

**其他电脑的路径可能不同。** 用 0.4.9d3 开发源码里的[只读工具](../tools/topology.py)先查目标机。无需安装 kext、配置设备属性或插入硬盘。在目标机的源码根目录执行以下命令。

```sh
python3 -B tools/topology.py
```

也可以在目标机保存一份完整的 IOService 快照，之后离线分析。快照含设备和系统标识，只在本地保管，不要上传到仓库或问题报告。仅截取名为 U4UP 的子树会丢失上级桥和根 UID。

```sh
mkdir -p local
(umask 077 && set -C && ioreg -a -l -p IOService > local/host.ioreg)
python3 -B tools/topology.py --ioreg local/host.ioreg
```

| 输出项 | 如何判断 |
|---|---|
| `upstream_ids`、`pci_hops` | 从 PCI 根向下，每一跳都有设备号和功能号，终点为 `1b21:2421`。外口、xHCI 和 NHI 不追加到属性路径 |
| `opencore_path` | 当前机器的候选路径。根 UID 缺失时显示 `null`。仅在独立查证 ACPI 根桥的 `_UID` 后，可加 `--root-uid` 和对应数值预览。手填值始终标注 `manual` |
| `external_windows`、`allocation_error` | 两个下行口的总线数量和内存窗口大小。缺失、重叠、父桥容纳不了子桥或内部 BAR 异常时停止给出有效窗口 |
| `differences` | 与 X870-I 参考配置的差异。首次配置前可能看到 `missing-marker`、`port-role` 和 `allocation`。路径相同也可能有资源差异 |

例如，参考机的第一跳在 ACPI 中为 `GPP7@20001`，在 IOService 中为 `GPP7@2,1`，在 OpenCore 中为 `Pci(0x2,0x1)`。另一个主板若根 UID 为 9，第一跳为设备 28、功能 3，下一跳直接到设备 0、功能 0 的 ASM4242 上行桥，则路径为 `PciRoot(0x9)/Pci(0x1C,0x3)/Pci(0x0,0x0)`。此例仅用于模拟。总线号随分配变化，不能填进 `PciRoot` 或 `Pci`。

退出码 0 仅表示已核对的字段一致。遇到差异、无法确定唯一控制器或证据不完整时返回非零。检测不调用固件，也无法确认 M625 的含义、USB 布线、显卡资源余量和系统内部布局。**其他主板请停在只读检查阶段。** 不要直接套用下方分配规则。

若已有配置副本，可在任意能识别路径的拓扑上单独核对 `ASM4242-Root016` 的位置和数据类型。此操作不生成配置，不判断这台机器是否需要该标记。

```sh
python3 -B tools/opencore.py --audit-path --ioreg local/host.ioreg --input local/before.plist
```

### 为新主板采集候选资料

只查路径时用上面的 `topology.py` 即可。需要核对板级布局时，确认两个外口均已空闲，在目标机运行[采集工具](../tools/capture_board.py)。采集期间保持接线不变。工具只读取注册表，不操作磁盘、固件或 EFI。空口检查不能代替安全弹出。

```sh
python3 -B tools/capture_board.py
```

默认先读 IOService，再读 IODeviceTree，最后复读 IOService。工具用注册表条目标识核对 PCI 桥、端点和两个空口的占位节点，再对照两次资源分配。仅输出 JSON，不保存原始快照。也可在同一次开机期间按以下顺序保存三份完整快照，在本地离线复查。请勿上传快照。

```sh
mkdir -p local
(
  set -eC
  umask 077
  ioreg -a -l -p IOService > local/before.ioreg
  ioreg -a -l -p IODeviceTree > local/tree.ioreg
  ioreg -a -l -p IOService > local/after.ioreg
) && python3 -B tools/capture_board.py --snapshots local/before.ioreg local/tree.ioreg local/after.ioreg
```

| 采集结果 | 含义 |
|---|---|
| `candidate` 有值，退出码 0 | 两次采样与[候选布局](../profiles/README.md)一致。顶层 `differences` 仍表示与参考板的差异。候选资料只用于离线复核 |
| `unconfigured` 有值 | 能记录现状，但缺少上行桥标记或外口资源不足。不会生成可用的分配规则 |
| `candidate: null` 或采集停止 | 查看 `capture_error` 或终端提示。缺少根 UID、端口占用、父链超过四跳或采样不一致时无法生成候选资料。不要手填缺失值 |

固件方法、USB 布线与整机资源余量需要单独核实。**不要把候选资料替换进参考配置，也不要根据采集结果直接修改 EFI。** 以下配置步骤仅适用于已核实的参考平台。

<a id="prepare049"></a>

## 2. 生成供审阅的副本

先核对[驱动版本与校验值](RELEASE.md)。0.4.7 已通过[双口混合接入与重插检查](VALIDATION.md#coexist047)，持续传输仍待验证。在源码根目录建 `local/`，把当前 `config.plist` **复制**为 `local/before.plist`。此目录会被 Git 忽略。副本包含机器专属数据，请勿上传。

### 从已配置的参考机升级

若已有下文中的 U4UP 属性与配套规则，脚本会先核对两者，再更新相关的 `Kernel → Add` 项。识别到旧版完整的 `25.6.0` 规则时，同步迁移该规则的两个版本字段，保留原注释和二进制内容。未提供 `--collection` 时仅核对配置。

```sh
python3 -B tools/opencore.py --board X870-I \
  --input local/before.plist --output local/proposed.plist
```

### 首次添加 PCIe 预留

首次添加时必须准备目标系统 `/System/Library/KernelCollections/BootKernelExtensions.kc` 的只读副本。将其放在 `local/BootKernelExtensions.kc`。在 Apple Silicon 上构建时同样需要目标 x86_64 系统的文件。更换系统构建后，也可对已有配置执行同一命令复核。

```sh
python3 -B tools/opencore.py --board X870-I \
  --input local/before.plist --collection local/BootKernelExtensions.kc \
  --output local/proposed.plist
```

工具先核对本地 IOPCIFamily 的两段连续内容和整条规则摘要。遇到构建不符、已有半套设置、重复驱动、冲突属性或输出文件已存在时停止。若系统镜像的布局无法识别，保留原配置。仓库不附带 Apple 系统组件。工具不挂载 EFI、不修改原文件、不重启。

## 3. 在 OpenCore 编辑器里复核三处变化

### Kernel → Add

将解压得到的 `ASM4242CM.kext` 放在**备用测试 EFI 的副本** `EFI/OC/Kexts/` 下。保留一份对应条目。

| 字段 | 值 |
|---|---|
| Arch | `x86_64` |
| BundlePath | `ASM4242CM.kext` |
| ExecutablePath | `Contents/MacOS/ASM4242CM` |
| PlistPath | `Contents/Info.plist` |
| MinKernel | `25.0.0` |
| MaxKernel | `25.99.99` |
| Enabled | `true` |

原有 `USBMap-UXHC.kext` 独立条目和 `ASM4242XHCIGeneric.kext` 通用匹配项会被停用，文件仍然保留。旧的 `ASM4242Probe.kext` 必须处于停用状态。若其他 USB 映射内还有 `MacPro7,1-UXHC` 或对 `pci1b21,2426` 的重叠匹配，请先处理重复项。工具无法从文件名判断所有第三方映射。保留 AMD XH00 的映射和蓝牙 HS07，勿停用整套 `USBPorts.kext`。

### DeviceProperties → Add

以下路径仅对应 X870-I 参考机。确认路径、板级固件和资源要求均适用后，才在这个上行桥下添加属性。

```text
PciRoot(0x0)/Pci(0x2,0x1)/Pci(0x0,0x0)/Pci(0x0,0x0)/Pci(0x0,0x0)
```

| 键 | 类型 | 十六进制值 |
|---|---|---|
| `ASM4242-Root016` | Data | `01` |

只写 U4UP。不要给两个外口分别添加 `PCI-Thunderbolt` 或旧的 `ASM4242-Port016`，曾有卡在开机进度条的记录。

### Kernel → Patch

从生成的 `local/proposed.plist` 复核整条 `ASM4242 U4UP slot roles and 16 MiB root request`。旧注释可能保留 `25G241`。目标为 `com.apple.iokit.IOPCIFamily`，架构为 `x86_64`，范围为 `25.0.0` 至 `25.99.99`，`Count = 1`、`Skip = 0`、`Limit = 79985`。槽位角色、范围标志和 16 MiB 根请求上限必须作为一条规则生效。不要手填、拆分或省略四个二进制字段。不要改启动参数。

## 4. 校验与回退

```sh
python3 -B tools/opencore.py --board X870-I \
  --input local/proposed.plist --check
plutil -lint local/proposed.plist
ocvalidate local/proposed.plist
```

使用与实际 OpenCore 配套的 `ocvalidate`。检查生成前后的配置差异，XML 缩进和 Data 换行可能变化。默认只检查配置副本。开发版在 `--check` 或 `--output` 时可加 `--ioreg local/host.ioreg`，要求已配置的参考机快照与板级资料一致。未预留资源的初始快照无法通过这项附加检查。注意查看其他启用的 IOPCIFamily 规则数量和 USB 映射冲突。

核验无误后再在测试副本中将新文件命名为 `EFI/OC/config.plist`。首次验证配置或使用 v0.4.7 时，启动前要安全弹出全部外置卷并断开两个口上的设备。带盘重启的实测条件见[第 6 节](#startup048)。遇到异常停止测试，使用独立介质恢复整套原配置、旧 kext 和原 USB 映射。不要只删除驱动而留下新增的 PCIe 分配规则。

<a id="startup047"></a>

## 5. 确认自动启动完成

OpenCore 在开机时加载启用的模块。控制器接管还需要通过拓扑和资源检查。v0.4.7 要求空口启动。驱动通过待机检查后会安排一次延迟 30 秒的自动唤醒，计时从检查通过开始。先保持两个口空闲，用以下只读命令分别检查加载和就绪状态。

```sh
kmutil showloaded --list-only | grep -F dev.zzzyy678.ASM4242CM
ioreg -r -l -c ASM4242PollControl -d 1 | grep -E 'ASMPollStage|ASMPollPhase|ASMPollTicks|ASM078State|ASM078Reason|ASM078WakeResult'
```

1. 核对实际安装的版本和 UUID，参考[构建结果](RELEASE.md)。
2. 观察到 `ASMPollStage` 为 `polling`、`ASMPollPhase` 为 7、`ASM078State` 为 1、`ASM078Reason` 和 `ASM078WakeResult` 均为 0。间隔两秒复查，确认 `ASMPollTicks` 递增。
3. 两口就绪后，先接一台设备，等它稳定后再接第二台。两端均使用同一网桥管理各自的两个端口时，两台电脑之间只接一根线。

也可以在目标机上运行一次[只读自检](../tools/startup_status.py)，间隔两秒核对同一控制器和两个端口。脚本不更改启动配置，不卸载驱动，也不请求重扫。

```sh
python3 -B tools/startup_status.py
```

- `ready` 表示两次核对通过、轮询计数递增。接入后还要单独检查磁盘挂载或网络连通性。
- `controller-absent` 表示模块已加载，控制器服务尚未出现。`nonempty_snapshots` 仅说明对应端口的缓存状态与空口不一致，拔线后仍可能保留。
- 主线脚本在此状态下按 1、2 号口给出 `port_evidence`。连续两次见到同一 PCIe 隧道、NVMe 和介质时显示 `tunneled-nvme-media`。仅有占用迹象且未见介质时显示 `occupied-no-media`。其他 PCI 设备、未见占用迹象、资料不足或变化分别显示 `other-pci`、`no-occupancy-evidence`、`uncertain`。这些值不能证明卷挂载、物理断开或可以拔线。
- `not-polling` 可在延迟唤醒阶段出现。若长时间未就绪，请保持空口复查。其他状态需检查版本、硬件和诊断记录。

v0.4.7 的[带盘重启对照](VALIDATION.md#startup047)中，首次开机可以看到两个卷，弹出重插后丢失。若用这一版带盘启动，请先安全弹出所有已挂载卷，再断开设备，保持两口空闲正常重启。勿重复加载或强制重扫总线。

<a id="startup048"></a>

## 6. 检查带盘热重启与重插

[0.4.8d10 实测](VALIDATION.md#l1048)时保留了已验证的 OpenCore 设置，1 号口空闲，2 号口接着一块 USB4 盘。发出正常重启请求前两个卷仍处于挂载状态。启动后先按第 5 节确认版本和轮询状态，再检查以下信息。

```sh
ioreg -r -l -c ASM4242PollControl -d 1 | grep -E 'ASM048Boot|ASM048Probe|ASM078State|ASM078Reason|ASM080'
system_profiler SPThunderboltDataType
diskutil list external physical
```

- `ASM048BootTunnels` 和 `ASM048BootOffered` 是按端口记录的位掩码。1 号口为 1，2 号口为 2。参考结果两者均为 2，`ASM048BootReason1` 和 `ASM048BootReason2` 均为 0。首次检查的 `online-property` 记录可以保留。
- 确认系统信息同时显示控制器、USB4 设备和当前速率，逐一核对原有数据卷的挂载状态。空闲口的 “Up to” 只说明能力。
- 若卷已出现而接管未完成，仍按在线存储处理。保留只读诊断结果，避免强制重扫或重复加载。用磁盘工具检查磁盘协议，已通过 USB 挂载的设备不会被强制切换为 PCI-Express。

### 0.4.8d9 和 0.4.8d10 重插诊断

[只读工具](../tools/startup_status.py)在控制器正常轮询时也会给出两口的 `port_evidence`。另看 `boot_replug`，从同一次开机的前后读数判断变化。字段缺失或相互矛盾时返回 `null`。

| 字段 | 含义 |
|---|---|
| `boot_mask` | 启动时已存在 PCIe 隧道的端口。以下掩码均按 1、2 号口分别取值 1、2 |
| `vacant_mask` | `ASM048BootVacant`，首次重插前连续两次看到通道和两个注册表平面空闲。快速重插可能没有此记录 |
| `attempts` | `ASM048BootProbes1/2`，两口分别进入运行中匹配检查的累计次数，包含拒绝。计数未变时不能推断拒绝原因 |
| `accepted_mask` | `ASM048BootReprobed`，开机端口中至少一次通过运行中匹配的端口。此记录不代表当前设备仍在线 |
| `link_writes` | 两口累计链路写入次数。已启用的链路无需写入。检查失败时另看 `ASM078Reason` 和 `ASM080Result` |

0.4.8d10 的 `ASM048ProbePort` 标记最近一次匹配检查中采样的目标口。为 0 时没有读到实时控制字。对应的 `ASM048ProbeControl`、`ASM048ProbeLink`、`ASM048ProbeSlot`、`ASM048ProbePM` 记录链路恢复前的首份样本，65535 表示读数不可用。两次实测均为 2 号口，控制字为 3090，链路为 4113，插槽和 PM 均为 0。随后 `ASM080Result=5`，控制字读回 3074。

若 0.4.8d10 的端口明确在线、两次完整的隧道与介质树一致，但插槽和链路缓存仍为 `0` 和 `0x1011`，只读工具会标注 `tunneled-nvme-media-cached-empty`。这只描述介质树与缓存的差异。控制器 `ready` 仅代表轮询及双口检查通过。即使匹配放行，仍应独立核对存储协议和卷。

### English quick reference

PCI paths vary by board and slot. From the 0.4.9d3 development source, run `python3 -B tools/topology.py` on the target or supply a full IOService plist with `--ioreg`. The path ends at the ASM4242 upstream bridge. A missing root UID leaves the path unset. A manual UID is for preview only. Use `--audit-path` with the snapshot and a configuration copy to compare an existing marker. Keep raw snapshots private. On any other board stop after the read-only checks.

With both external ports empty, run `python3 -B tools/capture_board.py` to compare two IOService reads around an IODeviceTree read. For offline review, pass three complete snapshots from the same boot in that order with `--snapshots`. A candidate describes observed PCI allocations only. Firmware, USB wiring and platform headroom require independent review. An unconfigured layout cannot be used to build a kext or generate an EFI.

Development version 0.4.9d3 targets x86_64 macOS Tahoe 26.x on the X870-I reference layout with the automatic MacPro7,1 profile. Both Kernel/Add and the PCI rule use Darwin 25.0.0 through 25.99.99. Hardware testing of earlier versions covers build 25G241 only. Use the commands above on a copy of the configuration. Supply the target's kernel collection for first-time setup and recheck it after system updates. Reusing an existing U4UP pair without the collection checks configuration only. The optional --build argument cannot verify the PCI or Thunderbolt layout. Review the single driver entry, one root property and one PCI rule. Keep the AMD XH00 map. Run the matching OpenCore validator. Use a separate test EFI and a proven recovery disk. Leave both ports empty on v0.4.7 and during initial setup. The 0.4.8d10 source build passed one warm restart with a USB4 drive on port 2 and two subsequent replug cycles. An existing USB 3 mount can stay on USB 3 across a restart. See [the attached-drive checks](#startup048). Run the read-only checks above and wait for polling, phase 7, state 1, zero reason and wake result, and advancing ticks. Attach one device at a time.
