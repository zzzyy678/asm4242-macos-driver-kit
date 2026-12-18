![ASM4242CM · macOS x86_64 · USB4 storage and Thunderbolt Bridge](docs/assets/asm4242.svg)

[简体中文](README.md) · **English**　｜　[Platform](profiles/README.md) · [Architecture](docs/ARCHITECTURE.md) · [Validation](docs/VALIDATION.md) · [Build](docs/RELEASE.md)

# ASM4242CM

> **Research prerelease · 0.4.8d7** passed one [warm restart with storage attached](docs/VALIDATION.md#warm048). Both volumes on a single USB4 NVMe drive were mounted when macOS received the restart request. After restart, the native controller came up, both volumes mounted automatically and port 2 and the drive each reported **40 Gb/s**. Replug after this boot, two preattached drives and cold starts remain unverified.

ASM4242CM connects the ASMedia ASM4242 to the built-in Thunderbolt stack on x86 macOS. USB4 NVMe storage appears in **System Information → Thunderbolt/USB4**. A direct connection to another Mac uses **Network → Thunderbolt Bridge**. USB 3 devices use a separate xHCI path.

> [!WARNING]
> **Version 0.4.8d7 is an unsigned research prerelease.** Hardware testing covers one reference system running macOS Tahoe 25G241, including one warm restart with a single drive attached to port 2. Cold boot with storage, replug after the attached boot, two preattached drives and sustained throughput remain unverified. Firmware, PCIe allocation and kernel-interface differences can cause boot stalls, freezes or data loss. Keep separate recovery media and avoid production systems.

[Download 0.4.8d7 and SHA-256](https://github.com/zzzyy678/asm4242-macos-driver-kit/releases/tag/v0.4.8d7) · [Verify the package](docs/RELEASE.md) · [Check startup](docs/OPENCORE.md#startup047)

## 0.4.7 historical features · USB4 storage alongside Thunderbolt Bridge

In the [mixed-device tests](docs/VALIDATION.md#coexist047), a USB4 NVMe drive used a native PCIe tunnel while a second Mac connected over Thunderbolt Bridge. Both ports negotiated **40 Gb/s** with either assignment. Both volumes mounted after a same-port replug on each port. The disk and volume identifiers stayed the same across a bridge reconnect.

- **Startup** · OpenCore loads the module at boot. After the empty-port checks pass, the driver schedules controller activation. Wait for [both ports to be ready](docs/OPENCORE.md#startup047) before attaching devices one at a time. The older v0.4.7 build requires empty ports at boot.
- **Device matching** · Each port tracks its own route, identity and PCIe topology or network service. No private enclosure UID or peripheral model allowlist is required. Host checks remain specific to the reference platform.
- **Cabling** · Two USB4 drives and two network links have [simulation coverage only](docs/VALIDATION.md#offline047). If both computers bridge their respective ports, use just one cable between the computers to avoid a network loop.
- **Transfer limits** · Short connectivity checks did not reach the [historical transmit stall near 4,100 entries](docs/VALIDATION.md#bridge044). The issue remains open. Avoid sustained transfers.

[OpenCore setup](docs/OPENCORE.md) · Enable **ASM4242CM.kext** once. The UXHC port map is built in. Disable the old standalone map and legacy ASM4242XHCIGeneric entry for this controller and keep the AMD XH00 map. One U4UP property and one paired PCIe allocation rule are still required at boot. The offline helper writes a new configuration copy.

## Reference results

| Path | Observed on hardware | Scope |
|---|---|---|
| Warm restart | Both downstream adapters and one upstream adapter bound. Both volumes mounted automatically. Zero read or write errors and retries. | 0.4.8d7 · port 1 empty, one drive on port 2 |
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

1. The reference OpenCore configuration reserves PCIe resources at boot. The driver checks firmware and bus windows. Version 0.4.8d7 can [verify a PCIe tunnel present at boot](docs/ARCHITECTURE.md#boot048) against both the device tree and the service tree before handing it to the Apple stack.
2. A hardware abstraction layer adapts NHI registers and completion notifications. It publishes a two-lane limit via `linkDetails`. The Apple stack handles discovery, tunneling and Thunderbolt networking.
3. After an empty-port boot and a same-port replug, the driver checks the previous endpoint is gone, verifies the enclosure and samples the bridge and queues again. If the selected bridge still has Link Disable set and all checks pass, the driver clears that bit once and reads it back. macOS enumerates the NVMe endpoint.

## Build without hardware

Use macOS, Xcode Command Line Tools, Python 3.9+ and the macOS 26.5 SDK with kernel headers. Run from the repository root.

```sh
make check
```

This cross-compiles for x86_64, checks imports, runs 3,609 integration scenarios with and without sanitizers, runs 65 Python unit tests, cross-checks the [dual-link queue decoder](tools/dual_status.py), tests the identity matcher and recomputes recorded storage metrics. Apple Silicon can run these checks. No kext loading, EFI changes or live disk benchmarks are involved.

**0.4.8d7** · `ASM4242CM.kext` · `dev.zzzyy678.ASM4242CM` · x86_64

Run `make kext` to build the unsigned ZIP and checksum. The reference platform still requires the 16 MiB U4UP allocation policy. Keep a tested recovery boot disk and a complete EFI backup. For initial setup, boot with USB4 storage and host cables disconnected. Never load two copies of the same driver.

[Compatibility and recovery](docs/COMPATIBILITY.md) · [Source guide](src/README.md) · [Storage tests](docs/STORAGE.md) · [Release checks](docs/RELEASE.md) · [Contributing](CONTRIBUTING.md) · [Changelog](CHANGELOG.md)

Original project material is licensed under the [MIT License](LICENSE). See [NOTICE](NOTICE.md) for third-party boundaries. This project is unaffiliated with Apple and ASMedia. Detailed lab notes are in Simplified Chinese.
