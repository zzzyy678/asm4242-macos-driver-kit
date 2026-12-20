# 驱动代码导航

[架构图](../docs/ARCHITECTURE.md) · [平台](../profiles/README.md) · [测试入口](../tests/test_kernel038.cpp)

从 [Info.plist](Info.plist) 的匹配关系开始读。[info.c](info.c) 声明内核模块。[PollHAL039.cpp](PollHAL039.cpp) 是 C++ 编译入口，包含板级准备代码和多个 `.inc` 片段。文件名末尾的数字保留实验阶段编号，当前包版本见 [VERSION](../VERSION)。

| 问题 | 阅读顺序 | 对应检查 |
|---|---|---|
| 如何确定主板路径 | [板级资料](../profiles/X870-I.json) → [构建生成](../tools/board_profile.py) → [资源检查](PortBudget036.hpp) | [只读检测](../tools/topology.py) · [两跳模拟](../tests/test_other049.cpp) |
| 启动时谁准备硬件 | [NativePrep039.cpp](NativePrep039.cpp) → [Board.hpp](Board.hpp) → [Reserve039.inc](Reserve039.inc) | [板级范围](../tests/test_scope038.inc) · [资源](../tests/test_budget036.inc) |
| 如何区分模块加载与双口就绪 | [Vacancy070.inc](Vacancy070.inc) → [PrepScope039.hpp](PrepScope039.hpp) → [startup_status.py](../tools/startup_status.py) | [空口检查](../tests/test_vacancy070.inc) · [状态解码](../tests/test_startup_status.py) |
| 带盘热重启如何接管 | [Wait048.inc](Wait048.inc) → [Departure048.inc](Departure048.inc) → [Witness048.inc](Witness048.inc) → [Probe078.inc](Probe078.inc) → [BootPeer048.inc](BootPeer048.inc) | [启动回放](../tests/test_preboot048.inc) · [退出确认](../tests/test_departed048.inc) · [匹配顺序](../tests/test_wait048.inc) |
| 带盘启动后怎样区分弹出、离开与重插 | [Auto078.inc](Auto078.inc) → [BootPeer048.inc](BootPeer048.inc) → [PeerScope061.inc](PeerScope061.inc) → [Link080.inc](Link080.inc) | [控制器保持打开的回放](../tests/test_wait048.inc) · [诊断](../tests/test_startup_status.py) |
| 什么时候上电 | [Control039.inc](Control039.inc) → [Auto078.inc](Auto078.inc) → [Power029.hpp](Power029.hpp) | [双口会话](../tests/test_dual078.inc) |
| 为什么需要轮询 | [PollHAL039.cpp](PollHAL039.cpp) → [Ring034.hpp](Ring034.hpp) → [Flow034.hpp](Flow034.hpp) | [队列](../tests/test_flow034.inc) |
| 接收通知和队列关闭 | [Service034.hpp](Service034.hpp) → [Access029.hpp](Access029.hpp) | [通知重试、撤销与读回](../tests/test_bridge041.inc) |
| 如何核对收发环的启用和回收 | [Access029.hpp](Access029.hpp) → [Service034.hpp](Service034.hpp) | [接收环启用](../tests/test_bridge044.inc) · [同步回收](../tests/test_bridge045.inc) |
| 如何观察两条网络连接 | [Flows047.hpp](Flows047.hpp) → [Control039.inc](Control039.inc) → [dual_status.py](../tools/dual_status.py) | [队列独立性](../tests/test_multiip047.inc) · [工具解码](../tests/test_dual_status.py) |
| 如何公布双通道 | [Info.plist](Info.plist) → [Link076.inc](Link076.inc) | [链路宽度](../tests/test_link076.inc) |
| 如何识别硬盘盒 | [Identity085.hpp](Identity085.hpp) → [PeerScope061.inc](PeerScope061.inc) → [Probe078.inc](Probe078.inc) | [身份](../tests/test_identity085.cpp) · [拒绝路径](../tests/test_refuse061.inc) |
| 空口启动后如何处理同口重插 | [Residue073.inc](Residue073.inc) → [Link080.inc](Link080.inc) | [占位项](../tests/test_residue073.inc) · [链路恢复](../tests/test_link080.inc) |
| 网桥在线时能否接入存储 | [Network046.inc](Network046.inc) → [Bridge046.hpp](Bridge046.hpp) → [Probe078.inc](Probe078.inc) | [两种顺序](../tests/test_coexist046.inc) · [不同设备](../tests/test_storage046.inc) |
| 如何识别另一口的存储隧道 | [Session078.hpp](Session078.hpp) → [Storage047.inc](Storage047.inc) → [Link080.inc](Link080.inc) | [双存储与混合切换](../tests/test_pair047.inc) |
| USB 3 为什么能单独工作 | [InterruptPolicy.inc](InterruptPolicy.inc) → [UsbProbe.inc](UsbProbe.inc) → [UsbInterrupt.hpp](UsbInterrupt.hpp) | [端口映射](../profiles/README.md) |

[prepare.py](../tools/prepare.py) 核对驱动元数据，在临时目录生成 `Board049.hpp` 和最终的 `Info.plist`，只在模拟构建时生成测试编译单元。源码中的 `Info.plist` 是模板，缺少构建时补入的 UXHC 端口映射和三处 PCI 匹配条件，请勿直接装入 kext。设备识别使用当前会话的注册表信息。修改头文件或包含顺序后请运行 `make check`。
