# EA3000 SDK

Public SDK for the Everactive **EA3000** chip on the **EA3000M-915** module and the **EA3000M-915-DK**.

Version **1.0.0**.

## What you need

- EA3000M-915-DK, powered from USB-C or a lab supply ([power and jumpers](docs/user_guide.md#power))
- [SEGGER J-Link](https://www.segger.com/products/debug-probes/j-link/) (default) or [NXP MCU-Link](https://www.nxp.com/part/MCU-LINK) on the Serial Wire Debug (SWD) header
- Linux, or Windows with Windows Subsystem for Linux (WSL) 2, plus Docker. macOS is beta: build in the dev container, flash from the Mac host

## What this repository contains

- Public headers (`include/`, `devices/`) and the prebuilt `lib/libsoc_ea3000.a`
- Five examples: LED, button, BME280/BME688, WRX wakeup, low power
- `ea3000-flash` for SWD programming and live trace
- [User guide](docs/user_guide.md)

Not in 1.0: the Evernet network protocol and media access control (MAC), and the BME688 gas/VOC channel. Wakeup stops at the wakeup-receiver (WRX) façade in `libsoc_ea3000.a`. New examples are published on the [releases page](https://github.com/EveractiveInc/EA3000-SDK/releases).

## First flash

Open the repo in the [dev container](docs/devcontainer.md), attach the probe, then:

```bash
./scripts/build_examples.sh
./scripts/flash_example.sh hello_led
```

The GPIO15 LED blinks. For text logs, build Debug and trace over the same probe (add `--probe mcu-link` to pick an MCU-Link when a J-Link is also attached):

```bash
BUILD_TYPE=Debug ./scripts/build_examples.sh
ea3000-flash trace --run-ram build/arm-examples-debug/examples/hello_led/hello_led
```

Do not flash a Debug ELF with `flash_example.sh`.

## Docs

| Doc | Use |
| --- | --- |
| [Getting started](docs/getting_started.md) | Host setup and first flash |
| [User guide](docs/user_guide.md) | End-to-end guide for the kit |
| [Pinout](docs/ea3000m_915_dk_pinout.md) | GPIO map for the EA3000M-915-DK |
| [Programming](docs/programming.md) | SWD flash |
| [Debugging](docs/debugging.md) | GDB and `ea3000-flash trace` |
| [Low power](docs/low_power.md) | `hello_low_power` knobs and their effect on current |
| [API](docs/api.md) | Public calls in `libsoc_ea3000.a` |
| [Examples](examples/README.md) | What each hello does |

To link the library from your own app, include `cmake/Ea3000SdkImported.cmake` and link `ea3000::soc`.

## AI / agent context

Coding agents: start with [AGENTS.md](AGENTS.md). Stay on the public headers. Do not reverse-engineer `lib/*.a`.

## License

See [LICENSE](LICENSE) and [NOTICE](NOTICE).
