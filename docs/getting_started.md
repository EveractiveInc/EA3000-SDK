# Getting started (EA3000M-915-DK)

Hosts: Linux, or Windows with Windows Subsystem for Linux (WSL) 2, with Docker (Desktop on Windows and macOS, Engine on Linux). On a Mac, build in the container and flash from the Mac host. Host details: [user guide](user_guide.md#what-you-need).

## Hardware

You need an **EA3000M-915-DK** (EA3000 on the EA3000M-915 module), a supply, and a [SEGGER J-Link](https://www.segger.com/products/debug-probes/j-link/) or [NXP MCU-Link](https://www.nxp.com/part/MCU-LINK) on the Serial Wire Debug (SWD) header. Power and jumper setup: [user guide](user_guide.md#power).

- **BME280 or BME688** on **SPI0** (`hello_bme` reads chip ID `0xD0`). SDK 1.0 reads temperature, humidity, and pressure.
- **Status LED** on **GPIO15** (active high). The ship image `hello_wakeup` blinks it twice at boot.
- **Button** on **GPIO6** (falling edge), which is also the address-strap LO pin.
- **Address strap HI** on **GPIO7** (R8 pull-up). A strap that reads high is 1.

### Short address (bootstraps → WRX short addr)

| GPIO7 (HI) | GPIO6 (LO) | Index `(HI<<1)\|LO` | Short address |
| --- | --- | --- | --- |
| 0 | 0 | 0 | **7** |
| 0 | 1 | 1 | **1** |
| 1 | 0 | 2 | **2** |
| 1 | 1 | 3 | **3** |

Helpers: `ea3000m_915_dk::configure_addr_bootstraps()` / `ea3000m_915_dk::short_addr_from_bootstraps()`
in [`include/board/ea3000m_915_dk_devkit.hpp`](../include/board/ea3000m_915_dk_devkit.hpp).

Production-module IEEE addressing is not in SDK 1.0; only these kit presets are defined.

Pin map: [ea3000m_915_dk_pinout.md](ea3000m_915_dk_pinout.md).

## Software prerequisites

The [devcontainer](devcontainer.md) provides all of these:

- ARM GCC Embedded toolchain (**10-2020-q4** recommended)
- CMake ≥ 3.16 and Ninja
- SEGGER J-Link tools
- Python 3 (for `ea3000-flash`)

## Quick build

```bash
./scripts/build_examples.sh
```

Or manually:

```bash
cmake -B build -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE=cmake/Ea3000ArmToolchain.cmake
cmake --build build --target hello_led hello_bme hello_wakeup
```

Examples link the prebuilt archives under `lib/`; no silicon source is needed.

## Flash to hardware

```bash
./scripts/flash_example.sh hello_led
```

Release images report status on the LED; there is no USB serial console. For text logs, run a Debug image over the same probe:

```bash
BUILD_TYPE=Debug ./scripts/build_examples.sh
ea3000-flash trace --run-ram build/arm-examples-debug/examples/hello_led/hello_led
```

Do not flash a Debug ELF with `flash_example.sh`. Details: [programming.md](programming.md) (including macOS) and [debugging.md](debugging.md). Sleep, clock, and SRAM tuning: [low_power.md](low_power.md).

## Naming

The chip is the **EA3000**. The module is the **EA3000M-915**. This board is the **EA3000M-915-DK**. Public C++ APIs use the `ea3000::` namespace.
