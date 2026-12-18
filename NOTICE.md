# 分发说明 / Notice

本项目独立研究 ASMedia ASM4242 与 macOS 的兼容性。Apple、macOS、Thunderbolt、ASMedia 等名称和商标归各自权利方所有，文中仅用于描述接口与兼容性。

尚未选定开源许可证。仓库公开仅允许浏览，不授予对外复制、修改或再分发的额外许可。源码、接口声明、端口映射和测量数据须另行核对来源与分发权。其他项目的许可证不自动适用。

0.4.8d7 研究预发布附件含未签名的 x86_64 驱动和校验文件。使用前请核对[平台限制](docs/COMPATIBILITY.md)与[文件摘要](docs/RELEASE.md)。

构建依赖单独取得的 Apple SDK 与工具链。仓库包含用于连接系统服务的接口声明和布局假设。未附带 Apple 内核、系统驱动实现、固件镜像、完整 EFI 或签名材料。

This independent compatibility study is unaffiliated with Apple and ASMedia. Trademarks belong to their respective owners. No open-source license has been selected. No additional rights to copy, modify or redistribute the material are granted here. Making this repository public grants no license to copy, modify or redistribute its contents. Sources, interface declarations, USB maps and measurements require separate rights review. The Apple SDK and toolchain must be obtained separately. The 0.4.8d7 prerelease includes an unsigned x86_64 kext and a checksum file.
