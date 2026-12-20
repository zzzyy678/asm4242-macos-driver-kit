# 下载、构建与校验 ASM4242CM

[首页](../README.md) · [OpenCore 配置](OPENCORE.md) · [兼容与恢复](COMPATIBILITY.md) · [实测记录](VALIDATION.md)

## 0.4.8d10 研究预发布版

从 [GitHub Release](https://github.com/zzzyy678/asm4242-macos-driver-kit/releases/tag/v0.4.8d10) 下载 [x86_64 驱动 ZIP](https://github.com/zzzyy678/asm4242-macos-driver-kit/releases/download/v0.4.8d10/ASM4242CM-0.4.8d10-x86_64.zip) 和 [SHA-256 校验文件](https://github.com/zzzyy678/asm4242-macos-driver-kit/releases/download/v0.4.8d10/ASM4242CM-0.4.8d10-x86_64.zip.sha256)。在两个文件所在目录执行以下命令。

```sh
shasum -a 256 -c ASM4242CM-0.4.8d10-x86_64.zip.sha256
unzip -l ASM4242CM-0.4.8d10-x86_64.zip
```

校验应返回 `OK`。将摘要与下方参考构建比对。ZIP 内含一份未签名的 `ASM4242CM.kext`，根目录和 kext 包内均附 MIT 许可证。GitHub 自动生成的 Source code 归档用于自行构建。请在安装前核对[参考平台和启动要求](COMPATIBILITY.md)，保留独立恢复介质。

本版[实测](VALIDATION.md#l1048)覆盖一次单盘热重启和两轮同口重插。0.4.8d8 与 0.4.8d9 的历史对照保留在[验证记录](VALIDATION.md#live048)。v0.4.7 的附件已撤下，下方保留复建摘要。

## 从源码构建一个 kext

准备 macOS、Git、Python 3.9+、Xcode Command Line Tools，以及含 Kernel.framework 头文件的 macOS 26.5 SDK。参考工具链为 Apple clang 21.0.0。可用 `SDKROOT` 指定 SDK。Apple Silicon 可运行宿主模拟并交叉编译 x86_64 驱动。

```sh
make check
make kext
```

`make check` 验证源文件清单、相对链接、版本、内核导入和嵌入的 USB 映射，运行普通与 ASan/UBSan 两套模拟、身份边界检查、OpenCore 配置测试和历史测速复算。全程不需要真实设备标识、本地 EFI 或系统内核镜像。

`make kext` 连续编译两次并比较结果，核对架构、Bundle ID、版本、签名状态和文件内容，再写入 `dist/`。若同名文件内容不同，会停止。只需要未压缩的 kext 时，运行 `./tools/build.sh --bundle`，输出位于 `build/bundle.*/`。

## 0.4.8d10 参考构建

以下摘要对应实测的未签名 x86_64 构建。运行 `make kext` 后，在 `dist/` 下用 `shasum -a 256 -c ASM4242CM-0.4.8d10-x86_64.zip.sha256` 核对本地归档，再与下表比较。不同工具链可能产生不同摘要。

| 项目 | 0.4.8d10 参考结果 |
|---|---|
| ZIP SHA-256 | `61056d6d845ed873db18da763db460e4286e5e8798d4df984b094d93b7ca7b50` |
| Mach-O UUID | `AF0F667F-1845-310C-B6FB-0BC31B6E74CB` |
| Mach-O SHA-256 | `632332375b262d5c09569ea77a5177dcd088de957b80286f3a1f9b0a8b594024` |
| Info.plist SHA-256 | `35184f109ba6a5a1aa4e4932dd865f5bf6b8066aee7f5de09420df16878b1a9b` |

<a id="build048"></a>

## 0.4.8d7 历史参考构建

执行 `make kext` 后在仓库根目录运行以下命令。此处的摘要用于复核[参考机热重启](VALIDATION.md#warm048)所用的本地构建，版本和工具链须一致。

```sh
cd dist
shasum -a 256 -c ASM4242CM-0.4.8d7-x86_64.zip.sha256
unzip -l ASM4242CM-0.4.8d7-x86_64.zip
```

| 项目 | 0.4.8d7 参考结果 |
|---|---|
| Bundle ID | `dev.zzzyy678.ASM4242CM` |
| ZIP SHA-256 | `59cf877943cd58005e948113f0326b2f62f81f4a5b2a9df9a561f69f76bd1c1b` |
| Mach-O UUID | `439E7BE7-8BD5-3009-AD3C-BA2A2DDE5A3B` |
| Mach-O SHA-256 | `09c42a9f75a596b434865fc6518def569d59993887f3c84a9e8a23edb06b617e` |
| Info.plist SHA-256 | `c8f057bb8bbe5b762b4087916a440ffc450c2bcdf3038b4997efef50ec2ed6dc` |

## v0.4.7 历史附件

| 文件 | 说明 |
|---|---|
| `ASM4242CM-0.4.7-x86_64.zip` | 单个未签名的 `ASM4242CM.kext`，包含一份 Info.plist 和一个可执行文件 |
| `ASM4242CM-0.4.7-x86_64.zip.sha256` | 压缩包的 SHA-256 校验文件 |

压缩包已包含 UXHC 端口映射。另按 [OpenCore 教程](OPENCORE.md) 检查启动期资源预留。构建工具不加载驱动、不操作 EFI。0.4.7 标为研究预发布版。[空口启动、双口混合接入和重连](VALIDATION.md#coexist047)通过。请逐次确认[控制器就绪](OPENCORE.md#startup047)。v0.4.7 尚不支持预插启动，双盘与双网桥仅做过离线模拟。约 4,100 项的网桥发送停顿仍待解决。

### 核对 v0.4.7 构建结果

以下命令只用于核对归档副本。

```sh
shasum -a 256 -c ASM4242CM-0.4.7-x86_64.zip.sha256
unzip -l ASM4242CM-0.4.7-x86_64.zip
```

| 项目 | 0.4.7 参考结果 |
|---|---|
| Bundle ID | `dev.zzzyy678.ASM4242CM` |
| ZIP SHA-256 | `11e116c67a6993cefac2bdf2246c189b9b2919d1c4aa433ed09c1efc46f03eab` |
| Mach-O UUID | `149CFDF6-CB24-3175-8958-9B9BB877B7D9` |
| Mach-O SHA-256 | `af15692d0cd9459c568e7c4d7e2a87c4994ee1e630ab464b38dd2ec388057600` |
| Info.plist SHA-256 | `a272dddcf1f59af20d69bc1ca1eb56fc676c1c07b067deb036744bde4112a4b3` |

本表的 ZIP 摘要对应 `make kext` 生成的归档。解压后的两个文件与实机加载版本逐字节一致。工具链和压缩库版本可能影响构建结果。核对摘要不能替代签名或实机测试。

## 源码分发

修改仓库后先暂存选定文件，执行 `make manifest`，复核并暂存 `MANIFEST.sha256`，再运行 `make check`。提交并确认工作区干净后，`make source` 从当前提交归档、解压并重新验证。`make snapshot` 从当前树生成一个只有初始提交、没有远端的独立仓库，检查树对象并复测。两者均不会上传文件。

公开前请复核[分发说明](../NOTICE.md)、组件来源和发布授权。使用新的独立快照，避免带出旧实验记录。不要分发配置副本、系统内核集合或派生的本机配置。
