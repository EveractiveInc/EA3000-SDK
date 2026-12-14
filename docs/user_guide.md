# EA3000M-915-DK User guide

This guide covers EA3000 software development kit (SDK) 1.0.0 and the EA3000M-915-DK.

Recommended use: Select an AI of your choice to read this guide, set up your host, and interact with the SDK.

## What you need

- EA3000M-915-DK
- Power: USB-C or a lab supply. See Section 1.2, Power.
- A [SEGGER J-Link](https://www.segger.com/products/debug-probes/j-link/) (default) or [NXP MCU-Link](https://www.nxp.com/part/MCU-LINK) debug probe, and a cable to the Serial Wire Debug (SWD) header (not provided).
- Host: Linux, or Windows with Windows Subsystem for Linux (WSL) 2. USB attach needs WSL kernel 5.10.60.1 or newer (`wsl --update`); see [Connect USB devices](https://learn.microsoft.com/en-us/windows/wsl/connect-usb). macOS builds in the container and flashes from the Mac host.
- Docker: Docker Desktop on Windows and macOS, Docker Engine on Linux.

The board has no Universal Serial Bus (USB) serial port. Programming and logs both go through the debug probe. A J-Link is used when attached; otherwise the MCU-Link is used. Probe setup is in Section 4, Programming firmware (SWD). Kit-specific names are in Section 9, Glossary.

![EA3000M-915-DK](images/EA3000M-DK.jpg)

## Power

Nominal kit voltage is **2.5 V**. Do not exceed **2.75 V** on **VCAP**, **SCAP**, or **VIN_PV**. General-purpose input/output (GPIO) voltage is **1.8 V**. Do not exceed **1.98 V**.

![EA3000M-915-DK power connections](images/EA3000M-power.png){ width=100% height=2.8in }

USB-C VBUS feeds VIN_PV through the on-board 2.5 V regulator. After the module asserts PWR_READY, VIN_PV also charges VCAP.

Jumpers:

- **J6**: leave open. It shorts USB VBUS to ground.
- **J8**: install for normal operation. Connects the module VCAP pin (`SB_VCAP`) to the VCAP rail on J2-1.
- **J7**: install to put the supercapacitor on the module SCAP pin (`SB_SCAP`).
- **J9**: user button. Leave installed unless probing GPIO6 or GPIO7.

Supplies:

- **USB-C**: plug in.
- **Lab supply on VCAP**: connect to **J2 pin 1 (VCAP)** and a J2 ground pin (even pins). Apply **2.75 V**, then reduce to **2.5 V** once the board turns on.
- **Lab supply on VIN_PV**: connect to **J2 pin 7 (VIN_PV)** and ground. Apply **2.5 V** with USB-C unplugged.

The status LED is GPIO15 and lights only when firmware drives it high. The ship image `hello_wakeup` blinks it twice at boot. The power LED runs from USB VBUS, gated by PWR_READY.

## What the SDK is

The public repository contains:

- Headers under `include/` and sensor helpers under `devices/`
- `lib/libsoc_ea3000.a`: the `ea3000::` chip façade, including the wakeup receiver (WRX). Calls are in Section 8, EA3000 API (1.0.0).
- Examples: `hello_led`, `hello_button`, `hello_bme`, `hello_wakeup`, `hello_low_power`. Details are in Section 1.6, Examples.
- `ea3000-flash` and `ea3000-sign`

Evernet, the Everactive network protocol and media access control (MAC), is not in 1.0.0. Wakeup in this SDK stops at the WRX radio interface.

BME688 gas/VOC is the Bosch BME688 gas channel for volatile organic compounds (VOC). SDK 1.0 reads only temperature, humidity, and pressure, on both the BME280 and the BME688.

New examples are published at [https://github.com/EveractiveInc/EA3000-SDK/releases](https://github.com/EveractiveInc/EA3000-SDK/releases).

## Install and first flash

1. Clone [https://github.com/EveractiveInc/EA3000-SDK](https://github.com/EveractiveInc/EA3000-SDK) at the 1.0.0 tag and open it in the development container (Section 3, Devcontainer).
2. On Windows, attach the probe to WSL 2 with `usbipd`. See Section 4, Programming firmware (SWD).
3. Power the kit (Section 1.2, Power) and connect the probe to the keyed SWD header.
4. Build and flash `hello_led` (Section 4, Programming firmware (SWD)).

The status LED blinks when `hello_led` runs, which confirms the toolchain, probe, and board. Debug logs over SWD are in Section 5, Debugging (SWD) and live status. Do not program a Debug executable and linkable format (ELF) file into flash.

## Pinout

The status LED is GPIO15, the button is GPIO6, and SWD is the keyed J4 connector. Full pin list: Section 6, EA3000M-915-DK Pinout.

## Examples

| Example | What you should see |
| ---------------- | ------------------------------------ |
| `hello_led` | GPIO15 blinks every 30 s |
| `hello_button` | Deep sleep until you press GPIO6, then a blink |
| `hello_bme` | Blinks about 1 Hz below 25 °C, about 0.5 Hz at or above. Debug trace prints °C, RH, hPa |
| `hello_wakeup` | Two blinks at boot, then N blinks after each WRX wakeup, where N is the `key_id` (1..5) |
| `hello_low_power` | Two blinks at boot, then 30 s deep-sleep windows. With `kBlinkEachWake`, a 150 ms pulse at each wake. See Section 7, Low-power programming |

The kit ships a Coral RF N535BP-915M USB dongle that sends the four wakeup messages `hello_wakeup` responds to, one per short address `{7,1,2,3}`. Its connection steps, commands, and payloads are in Section 2, Coral RF N535BP-915M Wakeup Transmitter User Guide.

## Low power

Stock `hello_low_power` is the baseline: Deep sleep, flash off, 8 KiB static random-access memory (SRAM) kept, WRX off. Change one knob at a time. See Section 7, Low-power programming.

SDK 1.0 does not publish microamp numbers. Compare direction on your own meter, with a Release image and the debugger not halted.

## Build your own image

Images must be signed. The example build runs `ea3000-sign` and produces `hello_*_crc32.bin`; an unsigned `.bin` does not boot. Flash steps are in Section 4, Programming firmware (SWD).

## Support

Email [support@everactive.com](mailto:support@everactive.com).
