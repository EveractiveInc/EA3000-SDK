# EA3000 / EA3000M-915-DK public SDK — agent context

This file is for humans and coding agents working **on applications that consume
the public PDK** (precompiled libs + open headers). Prefer these instructions
over guessing from binary names or reverse-engineering archives.

## What you are building on

| You get | You do **not** get |
|---------|-------------------|
| Public headers under `include/` | SOC / WRX / PMU / FLL register driver **source** |
| `lib/libsoc_ea3000.a` (precompiled) | Private monorepo (`embedded`) checkout |
| EA3000M-915-DK examples + `docs/*.md` (customer docs) | Evernet protocol / MAC / stack internals as source |
| `devices/` commodity sensor helpers | Permission to unpack or reverse `lib/*.a` |
| `ea3000-flash` + build/flash scripts | Experimental EAS/EOS voltage submodes |

SOC implementation is behind the façade in `include/chip/ea3000_chip.hpp`.
Customer code includes only the public headers under `include/`. Do not include
SOC register headers from the product tree.

**Evernet:** the MAC is not in the 1.0 public SDK. Wakeup demos use the WRX façade in `libsoc_ea3000.a` (`hello_wakeup`). Do not reconstruct Evernet internals, frame formats, or crypto.

## Canonical docs (read these first)

| Doc | Use when |
|-----|----------|
| [docs/getting_started.md](docs/getting_started.md) | Kit / toolchain bring-up |
| [docs/programming.md](docs/programming.md) | Flash / SWD |
| [docs/debugging.md](docs/debugging.md) | Debug vs Release, SWD `trace_log` |
| [docs/low_power.md](docs/low_power.md) | Sleep, clocks, SRAM, A/B current tests |
| [docs/ea3000m_915_dk_pinout.md](docs/ea3000m_915_dk_pinout.md) | GPIO / bootstraps / LED |
| [docs/user_guide.md](docs/user_guide.md) | Kit user guide (PDF is a release asset) |
| [examples/README.md](examples/README.md) | Which hello does what |

## Public API surface

Primary namespaces:

- `ea3000::` — chip façade (`include/chip/ea3000_chip.hpp`)
- `ea3000m_915_dk::` — board helpers (`include/board/ea3000m_915_dk_*.hpp`)

Important groups in `ea3000::`:

- Bring-up: `chip_init()`, `park_gpios_for_sleep()`, `minimize_sram_power()`
- GPIO: `gpio_*`, `gpio_subscribe`, `Pin`
- Sleep: `SleepMode`, `FlashPolicy`, `sleep_for`, `wait_for_event`, `sleep_ms`, sleep blockers
- Clocks: `ClockSource`, `clk_enable_ls_fll` / `clk_enable_hs_fll`, `clk_select`, `clk_out_dig_sys`
- SRAM: `sram_mask_keep_bytes`, `sram_set_power_mask` / `sram_get_power_mask`, retention APIs
- Peripherals: `peripheral_power_on/off`, SPI0 helpers, WRX radio façade (headers only)

The 1.0.0 catalog is [docs/api.md](docs/api.md).

Board must-call for flash-off sleep: `ea3000m_915_dk::use_ram_vectors()` before Deep + `FlashPolicy::PowerOff`.

## Examples to copy from

| Example | Pattern |
|---------|---------|
| `hello_led` | Minimal blink + park / minimize |
| `hello_button` | GPIO6 falling edge, deep sleep between presses, GPIO15 blink |
| `hello_bme` | SPI0 + BME280 or BME688 (chip ID `0xD0`: `0x60` / `0x61`) |
| `hello_wakeup` | WRX + GPIO6/7 bootstraps (kit ship image; final production-screen step) |
| `hello_low_power` | Tunable sleep/clock/SRAM via `config.hpp` |

`hello_bme` probes register `0xD0` and dispatches. BME688 gas/VOC is not implemented; temperature, humidity, and pressure use the same Q formats as the BME280 driver. Same SPI0 chip-select.

Prefer extending an example pattern over inventing new bring-up sequences.

## Build / flash / debug (customer tree)

```bash
./scripts/build_examples.sh                          # Release → eFlash
./scripts/flash_example.sh hello_low_power

BUILD_TYPE=Debug ./scripts/build_examples.sh         # RAM-linked Debug
ea3000-flash trace --run-ram \
  build/arm-examples-debug/examples/hello_low_power/hello_low_power
```

- **Release** = run from flash (LO_RAM ~6 KiB). Use for ammeter / low-power A/B.
- **Debug** = image in RAM; aggressive SRAM keep masks can kill the image.
- Do not flash a Debug ELF with `flash_example.sh`.

## Hard-won rules (do not regress)

### Clocks

- LS-FLL valid **Hz**: `196608` … `1015808` (multipliers **6..31** × 32768).
- **Never** request LS at `1048576` (mult 32) — HW programs the **HS** freq field.
- Product default LS target is mult **31** (`1015808` Hz).
- Enable path uses `CFG_AUTO_COARSE_CHANGE | CFG_FAST_ACQUIRE`; without them,
  mid/high LS rates often fail lock and **clk_sys stays on XTAL (~32.768 kHz)**.
- After failed `clk_enable_*`, do not assume FLL is selected — check `clk_source()` /
  `clk_sys_hz()` or scope.
- Scope observe (normal mode): `clk_out_dig_sys(true)` → **GPIO6 and GPIO7**,
  `PIN_FUNC_1`. DFT `PIN_FUNC_7` on GPIO0/1 is **not** available in normal mode.
- Deep sleep: hardware prefers XTAL; disable FLLs for true idle. Re-select FLL after wake.

### Sleep

- `FlashPolicy::PowerOff` requires RAM vectors.
- Cortex WFE **without** `SLEEPDEEP` often looks like Deep on the ammeter (FLL drops).
  For **clock A/B demos**, `hello_low_power` uses Normal = **active idle** (busy-wait)
  so XTAL/LS/HS deltas are visible; Deep = parked XTAL + true sleep.
- Isolate one knob at a time (`kActiveClock` / `kSleepMode` / `kSramPreset` / flash).

### SRAM

- Firmware mask: 1 bit = 2 KiB. **Physical banks are 8 KiB** — enabling any 2 KiB
  slice keeps the whole bank on.
- Example presets: `AllOn`, `Keep64KB`, `Keep32KB`, `Keep8KB` (minimum). No Keep4KB.
  `hello_low_power` ships at `Keep8KB`. Raise both `config.hpp` branches to
  `Keep32KB` before a Debug `--run-ram` session; Keep8KB can kill the RAM image.
- Never enable firmware retention (`MEM_EN_RTN` / PB-RET) on banks that still hold
  stack, `.data`, vectors, or live code — CPU stalls. Deep sleep uses HW AB-RET.
- `sram_set_power_mask` writes `MEM_EN_PWR` as two 32-bit stores; use
  `sram_get_power_mask` to confirm.

### Pins (EA3000M-915-DK)

- LED: GPIO15
- Addr bootstraps: GPIO6 (lo), GPIO7 (hi) — leave alone unless using clock-out
- Do not drive GPIO14 (RF_SW1) in park helpers

## Joulescope setup (optional, not part of the SDK)

The SDK does not ship a power-measurement script or a Joulescope dependency.
Anyone who wants current numbers installs [pyjoulescope_driver](https://joulescope-driver.readthedocs.io/en/latest/readme.html)
themselves (Python 3.12+). Leave it off `scripts/requirements.txt` and the
devcontainer image. Measure a **Release** `hello_low_power` image; change one
`config.hpp` knob at a time ([docs/low_power.md](docs/low_power.md)).

Wire the meter in series with the EA3000M-915-DK supply. On WSL, attach it like the
J-Link (`usbipd bind` / `usbipd attach --wsl`). While it is attached to WSL,
the Windows Joulescope UI cannot use it. `lsusb` should show JS110 `16d0:0e88`,
JS220 `16d0:10ba`, or JS320 `16d0:135a`. The devcontainer already runs
privileged with `/dev/bus/usb` mounted and as root, so udev rules are unnecessary
there. On a non-root WSL shell, install Joulescope's `99-joulescope.rules`
(`MODE="0666"`); the `uaccess` rules need a login seat WSL does not have.

```bash
python3 -m pip install --break-system-packages pyjoulescope_driver
python3 -m pyjoulescope_driver scan
python3 -m pyjoulescope_driver statistics --duration 40s
```

Use on-instrument statistics. Do not stream the full 1–2 Msps waveform over
usbip; that path drops packets. A JS110's sensor statistics are fixed at 2 Hz,
so each line is a 500 ms average (`i_std` stays 0). On a JS220 or JS320,
`--frequency` down to 1 Hz is the documented floor (a 1 s average of the 1 MHz
stream).

`hello_low_power` blinks at boot, then idles for `kSleepMs` (30 s). With
`kBlinkEachWake` it also drives the LED for 150 ms at the start of each wake.
Wait about 5 s after flash before recording,
and capture longer than the idle window. Drop statistic bins that sit well
above the idle current (the LED occupies only part of a bin) before averaging
the rest. Leave the firmware running; a halted debugger adds current, and SWD
left connected can too.

## What agents must not do

- Do not add `#include` of private SOC / WRX / Evernet implementation headers.
- Do not “improve” the PDK by vendoring extracted objects from `lib/*.a`.
- Do not document or regenerate Evernet wire formats, keys, or stack state machines
  from binaries.
- Do not commit secrets, J-Link scripts with credentials, or customer keys.
- Do not change `visibility.yaml` / private packaging layout unless the user is
  working in the **private packaging** repo and explicitly asks.

## Adding a new customer example

1. Mirror `examples/hello_led` CMake + `main.cpp` structure.
2. Link only public targets (`soc_ea3000`; Evernet only if required and public).
3. Call `ea3000m_915_dk::use_ram_vectors()` if using Deep + flash-off.
4. Keep tunables in a local `config.hpp` when A/B testing power.
5. Document user-facing steps in `docs/` and list the example in `examples/README.md`.

## Packaging-repo note (maintainers only)

If this checkout still contains `visibility.yaml`, `src/`, and `docs/internal/`,
you are in the **private packaging** tree that *produces* the public PDK. Customer
AI context should assume the **exported** tree (no `src/`, no Evernet sources).
Public export list lives in `visibility.yaml` → `public.sdk`.
