# ea3000-flash

Public SWD programming tools for the EA3000 SDK (EA3000M-915-DK).

## Commands

| Command | Purpose |
|---------|---------|
| `ea3000-sign --in X.bin --out X_crc32.bin` | Post-build CRC footer |
| `ea3000-flash list-probes` | List USB-visible J-Link and MCU-Link probes |
| `ea3000-flash probe` | Test the selected probe + SWD (pyOCD, under-reset) |
| `ea3000-flash program-boot IMAGE` | Flash signed image to boot slot @ `0x0` |
| `ea3000-flash trace --run-ram ELF` | Load RAM Debug ELF, then poll ring-buffer traces |
| `ea3000-flash trace` | Reconnect and poll (after a prior load; core still in RAM) |
| `ea3000-flash run-ram ELF` | Load only and start core (then use `trace`) |

`--probe auto` (the default) uses a J-Link when one is attached, otherwise an MCU-Link. `--probe mcu-link` forces the MCU-Link when both are plugged in. `--probe jlink` requires a J-Link. The MCU-Link must be on its factory CMSIS-DAP firmware, on the 10-pin J4 cable, with the kit powered from its own supply.

Requires SEGGER J-Link software on the host/container when a J-Link is used. Set `JLINK_LIB` if the
library is not auto-detected (or pass `--jlinklib` to `trace` and `run-ram` only). Flash/probe
use **pyOCD** for both probes. `trace` uses the J-Link library directly for a J-Link, and pyOCD
for an MCU-Link. Those two libraries are never loaded in the same process.

See [docs/programming.md](../../docs/programming.md) and
[docs/debugging.md](../../docs/debugging.md).
