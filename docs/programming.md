# Programming firmware (SWD)

Program SDK examples to the EA3000M-915-DK over Serial Wire Debug (SWD), with a [SEGGER J-Link](https://www.segger.com/products/debug-probes/j-link/) (default) or an [NXP MCU-Link](https://www.nxp.com/part/MCU-LINK).

Linux and Windows with Windows Subsystem for Linux (WSL) 2 are the primary hosts. On macOS, build in the container and flash from the Mac host (see macOS below).

## Hardware

- EA3000M-915-DK, powered as in Section 1.2, Power
- J-Link, MCU-Link, or MCU-Link Pro on the keyed SWD header (J4)
- USB cable from the probe to the host

A J-Link is used whenever one is attached. With only an MCU-Link attached, programming, trace, and `run-ram` use it with no flag. Pass `--probe mcu-link` to pick the MCU-Link when both are attached, or `--probe jlink` to require a J-Link.

For an MCU-Link, use its 10-pin Cortex cable and leave the factory CMSIS-DAP firmware installed. On an MCU-Link Pro, leave target power off: it outputs 3.3 V and kit GPIO is 1.8 V.

Pin map: Section 6, [EA3000M-915-DK Pinout](ea3000m_915_dk_pinout.md).

## Prerequisites

| Item | Notes |
| -------------- | ------------------------------------ |
| Dev container | Recommended. Includes ARM GCC, `ea3000-flash`, and `JLinkExe` |
| J-Link | Shows as SEGGER `1366:` in `lsusb` |
| MCU-Link | NXP CMSIS-DAP, product string `MCU-Link`, factory firmware |
| Signed image | `hello_*_crc32.bin`. The build signs automatically; plain `hello_*.bin` does not boot |

## Linux / WSL 2

1. Open the repo in the devcontainer (Section 3, [Devcontainer](devcontainer.md)).
2. After pulling SDK changes, run **Dev Containers: Rebuild Container**. Check that `/opt/SEGGER/JLink/libjlinkarm.so` exists.
3. On Windows, attach the probe to WSL 2 (below).
4. Flash. `flash_example.sh` builds the target first:

```bash
ea3000-flash probe   # optional sanity check
./scripts/flash_example.sh hello_led
```

The GPIO15 LED blinks. Pass criteria for the other examples are in Section 1.6, Examples.

### WSL 2 USB (Windows host)

USB attach needs WSL kernel 5.10.60.1 or newer (`wsl --update`); see [Connect USB devices to WSL](https://learn.microsoft.com/en-us/windows/wsl/connect-usb). Install [usbipd-win](https://github.com/dorssel/usbipd-win), then in **PowerShell (Administrator)**:

```powershell
usbipd list
usbipd bind --busid <BUSID>
usbipd attach --wsl --busid <BUSID>
```

Verify inside the container:

```bash
lsusb | grep -i segger
test -d /dev/bus/usb && echo "USB device nodes OK"
ea3000-flash list-probes
JLinkExe -USB <serial> -Command "exit"
```

Without `--privileged` and the `/dev/bus/usb` mount, `list-probes` can succeed while `probe` and `JLinkExe` fail with *Cannot connect to the probe/programmer*. Close SEGGER GUI tools and any other container holding the probe.

## Manual commands

```bash
# Re-sign (usually unnecessary — CMake does this on build)
ea3000-sign --in build/arm-examples/examples/hello_led/hello_led.bin \
              --out build/arm-examples/examples/hello_led/hello_led_crc32.bin

# Flash to boot slot @ 0x0
ea3000-flash program-boot build/arm-examples/examples/hello_led/hello_led_crc32.bin
```

### Multiple J-Link probes

```bash
./scripts/flash_example.sh hello_led --serial-number 123456789
```

List probes with `ea3000-flash list-probes`, `JLinkExe` (connect dialog), or the sticker on the debugger. An MCU-Link line looks like `mcu-link <serial>`.

### Options

| Flag / env | Default | Purpose |
| ---------------- | ----------- | ------------------------------------ |
| `--probe` | `auto` | `jlink`, `mcu-link`, or `auto` (J-Link if one is attached, else MCU-Link) |
| `--swd-speed` | `1000` | SWD clock (kHz) |
| `--serial-number` | auto | Select a probe by USB serial (integer for J-Link, id string for MCU-Link) |
| `JLINK_LIB` | auto-detect | Path to `libjlinkarm.so` / `.dylib` (there is **no** `--jlinklib` flag on `program-boot`; `trace` and `run-ram` accept `--jlinklib`) |

## Troubleshooting

| Symptom | Check |
| -------------------------------------------- | ------------------------------------ |
| `Failed to write ram image` / SWD verify fail | Run `ea3000-flash probe` first; usually target power or SWD wiring |
| `Connect() failed` / SWD connect fails | Kit power, SWD cable, probe attached to WSL 2 (`usbipd`), SEGGER tools holding the probe. Try `--swd-speed 500` |
| `--probe jlink` with only an MCU-Link attached | Expected. Auto uses the MCU-Link; `--probe jlink` does not |
| `libjlinkarm.so: No such file` | Rebuild devcontainer; confirm `/opt/SEGGER/JLink/libjlinkarm.so` exists; or set `JLINK_LIB` |
| `JLinkExe` / probe not found | WSL 2: `usbipd attach`; Linux: udev / device; **macOS: flash from the host**, not the container ([§ macOS](#macos)) |
| `pyOCD cannot open` probe (but `list-probes` works) | Rebuild devcontainer (needs `--privileged` + `/dev/bus/usb`); stop other containers using the probe; close SEGGER GUI; `usbipd detach` then `attach --wsl` |
| Flash OK but no boot | Image must be `*_crc32.bin`; rebuild with `ea3000-sign` installed |
| `ea3000-sign not found` warning in CMake | `pip install packages/ea3000-flash` or reopen devcontainer |
| Slow / flaky SWD | Lower `--swd-speed` (e.g. `500`) |
| macOS: probe never appears in container | Expected — use native host flash ([§ macOS](#macos)) |
| macOS: pyOCD crash / flaky probe open | Retry, or use Linux or WSL 2 |

## macOS

Build in the dev container (`./scripts/build_examples.sh`), then flash from a Mac host terminal, not the container shell.

### One-time Mac host setup

1. Install [Docker Desktop for Mac](https://docs.docker.com/desktop/setup/install/mac-install/) and wait until it reports **Docker is running**.
   - **Apple Silicon (M1/M2/M3):** the image is **linux/amd64**; Docker runs it under emulation (slower builds). If you hit architecture errors, enable Rosetta/virtualization in Docker Desktop settings, or set `"platform": "linux/amd64"` under `"build"` in `.devcontainer/devcontainer.json`.
2. Install the **Dev Containers** extension (VS Code: Microsoft; Cursor: Anysphere).
3. Install [SEGGER J-Link software for macOS](https://www.segger.com/downloads/jlink/)
   (provides `/Applications/SEGGER/JLink/libjlinkarm.dylib`).
4. From the SDK root on the Mac host:

   ```bash
   # Prefer Python 3.12+ (Homebrew example)
   /opt/homebrew/opt/python@3.12/bin/python3.12 -m venv .venv
   source .venv/bin/activate
   pip install -e packages/ea3000-flash
   export PATH="/Applications/SEGGER/JLink:$PATH"
   # Optional override if auto-detect fails:
   export JLINK_LIB=/Applications/SEGGER/JLink/libjlinkarm.dylib
   ```

### Every flash (Mac host)

Close **JLinkExe** / SEGGER GUI before flashing. Activate the venv, then:

```bash
source .venv/bin/activate
ea3000-flash probe   # optional
ea3000-flash program-boot \
  --serial-number <J-Link-serial> \
  --swd-speed 1000 \
  build/arm-examples/examples/hello_led/hello_led_crc32.bin
```

### Fully native

With ARM GCC **10-2020-q4**, CMake, and Ninja installed on the Mac:

```bash
./scripts/flash_example.sh hello_led
```

`ea3000-flash` finds `libjlinkarm.dylib` under `/Applications/SEGGER/JLink/`; set `JLINK_LIB` to override.

## Tooling

Flashing and signing ship in the `ea3000-flash` package (`packages/ea3000-flash/`). Programming uses pyOCD with `connect_mode: under-reset` on both probes. `ea3000-flash trace` uses the J-Link library for a J-Link and pyOCD for an MCU-Link, never both in one process.
