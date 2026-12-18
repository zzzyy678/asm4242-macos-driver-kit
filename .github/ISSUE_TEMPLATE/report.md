---
name: 兼容性与故障 / Compatibility report
about: 记录连接路径与最后正常状态 / Describe the path and last healthy state
title: "[ASM4242CM] "
---

<!-- 不要上传完整日志、EFI、UID、硬盘盒型号或地址。发生冻结或读写错误后无需再次复现。 -->
<!-- Omit raw logs, EFI files, UIDs, enclosure models and addresses. Do not repeat unsafe failures. -->

### 环境 / Setup
- ASM4242CM 版本及配置类别 / Version and profile
- macOS 构建号、主板、端口 / macOS build, board and port
- 路径 / USB4 NVMe, Thunderbolt Bridge, USB 3 or boot
- 空口启动与自检结果 / Were both ports empty at boot? Include the startup_status.py state.
- 两个端口的用途、接入顺序及协商速率 / Port roles, connection order and negotiated speeds

### 预期与实际结果 / Expected and observed
<!-- 首次插入、同口重插或换口 / First connection, same-port replug or port change -->

### 最后正常状态及脱敏计数 / Last healthy state and redacted counters
