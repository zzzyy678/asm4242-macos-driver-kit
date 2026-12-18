# 反馈与代码检查

[English overview](README.en.md) · [兼容范围](docs/COMPATIBILITY.md) · [验证记录](docs/VALIDATION.md)

## 报告问题

先说明运行版本、macOS 构建号、板型、端口和实际走的路径。区分首次插入、同口重插和换口。只贴必要的计数与经过脱敏的短片段。遇到卡启动、冻屏、磁盘错误或散热异常，记录最后一次正常状态即可，无需再次复现。

请勿上传完整 EFI、IORegistry、系统报告、原始崩溃包、个人文件路径、设备序列号、硬盘盒型号、UID、网络地址或本地配置。敏感问题请勿在公开讨论中披露细节。

提交双口问题时，请按连接顺序列出两个口的用途，注明启动时是否空口、[自检](docs/OPENCORE.md#startup047)返回的状态和各口协商速率。若涉及重插，请说明另一口的卷或网桥是否保持在线。区分协商速率、短包往返和持续吞吐。

## 提交改动前

- 把问题缩小到单个阶段，先补通过和拒绝两条路径的模拟测试。说明会访问哪些寄存器，失败时怎样停止。
- 在 macOS 上运行 `make check`。源文件清单发生变化时，先暂存选定文件，运行 `make manifest`，复核并暂存 `MANIFEST.sha256` 后再检查。
- 按版本分开记录模拟结果和实机证据。网桥记录需注明方向、字节数和重传。存储记录需注明文件系统、样本量及刷盘方法。
- 仅提交有权分享的源码和最小化样本。请先阅读 [分发说明](NOTICE.md)。

## Reporting in English

Include the build number, board, port, connection path, expected result and last healthy state. Distinguish a first connection from a replug. Do not repeat an unsafe failure. Omit identifiers, enclosure models, addresses, full logs, EFI files and local profiles. Run `make check` for code changes. Label simulations and hardware observations separately. For dual-port reports, include the attach order, both port roles and the startup check result.
