# EA3000M-915-DK examples

| Example | Links | Demonstrates |
|---------|-------|--------------|
| `hello_led` | `ea3000::soc` | GPIO15 blink (~30 s period) |
| `hello_button` | `ea3000::soc` | GPIO6 press wakes deep sleep and blinks GPIO15 |
| `hello_bme` | `ea3000::soc` | BME280 or BME688 on SPI0 (chip ID `0xD0`); LED ~1 Hz if T < 25 °C, ~0.5 Hz if T ≥ 25 °C |
| `hello_wakeup` | `ea3000::soc` | WRX + address bootstraps + key_id → LED. Kit ship image; final step of the private production screen. |
| `hello_low_power` | `ea3000::soc` | Sleep / clock / SRAM presets (`config.hpp`). Step-through: [docs/low_power.md](../docs/low_power.md) |

## Release (eFlash)

```bash
./scripts/build_examples.sh
./scripts/flash_example.sh hello_led
```

Details: [../docs/programming.md](../docs/programming.md).

## Debug (RAM) — two host options

Build once, then pick **either** interactive GDB **or** live SWD trace (not both at
once — one probe owner):

```bash
BUILD_TYPE=Debug ./scripts/build_examples.sh
```

1. **Breakpoints / step** — Run and Debug → `hello_* (Debug SWD)` for a J-Link, or `hello_* (Debug SWD, MCU-Link)` for an MCU-Link → **F5**
   (GDB loads the ELF into RAM; do **not** `flash_example.sh` a Debug image).
2. **Live `trace_log` lines** — free-run without GDB:
   ```bash
   ea3000-flash trace --run-ram build/arm-examples-debug/examples/hello_led/hello_led
   # later reconnects: ea3000-flash trace
   ```

Full detail: [../docs/debugging.md](../docs/debugging.md).
