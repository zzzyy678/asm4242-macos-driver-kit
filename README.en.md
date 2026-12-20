![ASM4242CM · macOS x86_64 · USB4 storage and Thunderbolt Bridge](docs/assets/asm4242.svg)

[简体中文](README.md) · **English**　｜　[Platform](profiles/README.md) · [Architecture](docs/ARCHITECTURE.md) · [Validation](docs/VALIDATION.md) · [Build](docs/RELEASE.md)

# ASM4242CM

ASM4242CM connects the ASMedia ASM4242 to the built-in Thunderbolt stack on x86_64 macOS. USB4 NVMe drives use PCIe tunnels. A direct connection to another Mac uses Thunderbolt Bridge. USB 3 devices use a separate xHCI path.

**[Download the 0.4.8d10 kext ZIP](https://github.com/zzzyy678/asm4242-macos-driver-kit/releases/download/v0.4.8d10/ASM4242CM-0.4.8d10-x86_64.zip)** · [SHA-256](https://github.com/zzzyy678/asm4242-macos-driver-kit/releases/download/v0.4.8d10/ASM4242CM-0.4.8d10-x86_64.zip.sha256) · [Release notes](https://github.com/zzzyy678/asm4242-macos-driver-kit/releases/tag/v0.4.8d10) · [OpenCore setup and upgrades](docs/OPENCORE.md)

> [!WARNING]
> **Unsigned research build.** Hardware testing covers one X870-I reference topology with the MacPro7,1 profile running x86_64 macOS Tahoe 25G241. Firmware, PCIe allocation and kernel layout differences can cause boot stalls, freezes or data loss. Back up data and EFI, keep separate recovery media and avoid production systems.

**Development build 0.4.9d3** targets **macOS 26.x (Darwin 25.x)**. [Update both OpenCore entries](docs/OPENCORE.md#tahoe049) to extend the driver and PCI rule to the same range. Kernel layouts and Thunderbolt services on other builds remain unverified.

The development tools support [read-only PCI discovery and board capture](docs/OPENCORE.md#discover049) without installing a kext. Run `python3 -B tools/topology.py` from the source directory on the target Mac to find the ASM4242 upstream path and inspect both port budgets. With both ports empty, [capture_board.py](tools/capture_board.py) can generate a candidate layout for offline review. This build has offline coverage only. Firmware activation remains limited to the X870-I reference layout.

## 0.4.8d10 fixes USB 3 fallback after a warm restart

A drive attached at boot could mount normally, then take much longer to mount over USB 3 after a safe eject and replug. The driver now checks that the previous endpoint has left and preserves the existing L1 power-saving setting when restoring the PCIe link.

The [hardware test](docs/VALIDATION.md#l1048) began with both volumes mounted on one USB4 NVMe drive on port 2. After a normal warm restart, two consecutive safe eject and physical replug cycles restored native PCIe. Both ends negotiated **40 Gb/s**. Both volumes mounted about **2.9 seconds** after the first device observation in each cycle. Storage errors and retries stayed at zero. Sustained throughput was not measured.

- **Verify the transport.** Check the device and current link rate in System Information → Thunderbolt/USB4, then confirm PCI-Express in Disk Utility. Both volumes can also appear over USB 3.
- **Already mounted over USB 3?** A restart can leave the drive on USB 3. The driver keeps online disks connected. Before unplugging, safely eject all volumes on the drive. If ejection fails, leave it connected.
- **Coverage.** This build has one hardware warm restart with one drive on port 2. A drive present at boot on port 1 and two-drive replug scenarios have simulation coverage only.

## Installation and startup

1. Check the [reference platform](profiles/README.md) and [package checksum](docs/RELEASE.md). Load one copy of `ASM4242CM.kext` in OpenCore. The UXHC port map is built in.
2. Follow the [OpenCore guide](docs/OPENCORE.md) to verify the U4UP property and matching 16 MiB PCIe allocation rule. Reuse an existing verified pair. Disable duplicate UXHC mappings and keep the AMD XH00 Bluetooth map.
3. For initial setup, boot with both ports empty. Wait for [controller readiness](docs/OPENCORE.md#startup047) before attaching devices one at a time. Use the [attached-drive checks](docs/OPENCORE.md#startup048) to verify a warm restart.

## Dual ports and Thunderbolt Bridge

[Hardware tests on 0.4.7](docs/VALIDATION.md#coexist047) covered one USB4 drive alongside one Thunderbolt Bridge connection. Both ports negotiated 40 Gb/s with either assignment. The driver checks route, identity and topology per port without a preset enclosure UID. Two drives or two network peers have [simulation coverage only](docs/VALIDATION.md#offline047).

When both computers bridge their respective ports, use only one cable between them to avoid a loop. The [transmit stall near 4,100 entries](docs/VALIDATION.md#bridge044) remains open. This release addresses storage. Avoid sustained bridge transfers.

## Reference results

| Path | Observed on hardware | Scope |
|---|---|---|
| Replug after a warm restart | Native NVMe and both volumes returned twice. Both ends negotiated **40 Gb/s**. No storage errors or retries. | 0.4.8d10 · one warm restart, single drive on port 2, no throughput test |
| Single kext | Two Apple downstream adapters ready, four UXHC ports published and Bluetooth HS07 present. | 0.4.7 · historical build, empty ports at startup, existing U4UP policy |
| Mixed connections | Both links negotiated **40 Gb/s**. Both volume directories were readable. **18/18** ICMPv6 replies in each direction across six rounds. | 0.4.7 · One bridge-only round and five mixed rounds. See [monitoring gaps](docs/VALIDATION.md#coexist047). |
| Concurrent storage | USB4 port 2 negotiated **40 Gb/s** on first attach and replug. USB 3 port 1 negotiated **10 Gb/s**. All seven volumes mounted concurrently. | 0.4.0 · two enclosures |
| USB4 storage | Both ports negotiated **40 Gb/s** separately. Read-only NTFS and writable exFAT volumes mounted again after a same-port replug. | 0.3.18 · one enclosure |
| Sequential NVMe | **2,975.23 MB/s read** · **2,426.75 MB/s write** | 0.3.18 · port 1, exFAT, 6 GiB each way, writes include flushes |
| Thunderbolt Bridge | Port 2 negotiated **40 Gb/s**. The host sent **99.90 Mb/s** to the Air and received **113.15 Mb/s**. | 0.4.3 · 64 KiB of TCP data each way, about 5 ms per transfer. Sustained throughput remains untested. |
| Thunderbolt Bridge | Port 2 negotiated **40 Gb/s**. The host sent **100.35 Mb/s** to the Air and received **110.45 Mb/s**. | Earlier 0.4.2 short test · first connection, 64 KiB of TCP data each way |
| Thunderbolt Bridge | Port 2 negotiated **40 Gb/s**. The host sent **123.57 Mb/s** to a MacBook Air and received **126.89 Mb/s**. | 0.4.1 · first connection, 512 KiB each way, 16 KiB requested send buffer |
| USB 3 and power | Storage reads worked on each port in earlier tests. The Air indicated charging on 0.3.17. | Power delivery wattage was not measured. |
| Bluetooth | A separate XH00 port map restored HS07 and Bluetooth connectivity. | Board-specific mapping |

**40 Gb/s is the negotiated link rate.** On 0.4.1 the transmit counter stopped at 4,100 entries with aggregation enabled and at 4,099 [with aggregation disabled](docs/VALIDATION.md#bridge041-legacy). In both runs the Air timed out waiting for the single 256-byte UDP datagram in the last batch. See the [measurements](docs/VALIDATION.md#bridge041) and [read-only diagnostics](docs/VALIDATION.md#bridge-diagnostics).

## How it works

1. The reference OpenCore configuration reserves PCIe resources at boot. The driver checks firmware and bus windows. The driver can [verify a PCIe tunnel present at boot](docs/ARCHITECTURE.md#boot048) against both the device tree and the service tree before handing it to the Apple stack.
2. A hardware abstraction layer adapts NHI registers and completion notifications. It publishes a two-lane limit via `linkDetails`. The Apple stack handles discovery, tunneling and Thunderbolt networking.
3. On a same-port replug, the driver confirms the previous endpoint is gone, verifies the enclosure and checks the bridge and queues. If the selected bridge still has Link Disable set and all checks pass, the driver clears that bit once and reads it back. Version 0.4.8d10 also checks and preserves the existing L1 power-saving setting. macOS enumerates the NVMe endpoint.

## Build without hardware

Use macOS, Xcode Command Line Tools, Python 3.9+ and the macOS 26.5 SDK with kernel headers. Run from the repository root.

```sh
make check
```

This cross-compiles for x86_64, checks imports, runs 3,610 integration scenarios with and without sanitizers, checks 90 warm-boot replug cases, runs 100 Python unit tests including a [second board simulation](docs/VALIDATION.md#profile049), cross-checks the [dual-link queue decoder](tools/dual_status.py), tests the identity matcher and recomputes recorded storage metrics. Apple Silicon can run these checks. No kext loading, EFI changes or live disk benchmarks are involved.

**Development source 0.4.9d3** · `ASM4242CM.kext` · `dev.zzzyy678.ASM4242CM` · x86_64 · [Rebuild release 0.4.8d10](docs/RELEASE.md)

Run `make kext` to build the unsigned ZIP and checksum. The reference platform still requires the 16 MiB U4UP allocation policy. Keep a tested recovery boot disk and a complete EFI backup. For initial setup, boot with USB4 storage and host cables disconnected. Never load two copies of the same driver.

[Compatibility and recovery](docs/COMPATIBILITY.md) · [Source guide](src/README.md) · [Storage tests](docs/STORAGE.md) · [Release checks](docs/RELEASE.md) · [Contributing](CONTRIBUTING.md) · [Changelog](CHANGELOG.md)

Original project material is licensed under the [MIT License](LICENSE). See [NOTICE](NOTICE.md) for third-party boundaries. This project is unaffiliated with Apple and ASMedia. Detailed lab notes are in Simplified Chinese.
