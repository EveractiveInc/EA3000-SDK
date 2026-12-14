# Debugging (SWD) and live status

Debug the hello examples and read live status over Serial Wire Debug (SWD). The J-Link and MCU-Link use the same cable and RAM image; probe selection is in Section 4, [Programming firmware (SWD)](programming.md). Cortex-M0+ has no ITM/SWO, so status is a RAM ring buffer polled over SWD.

A Debug build supports two workflows. Use one at a time; both need the probe.

| Mode | How | Use when |
| ------------------------------- | ---------------------------------- | ----------------------------------- |
| Interactive GNU Debugger (GDB) | **F5** → `hello_* (Debug SWD)` | Breakpoints, step, inspect (J-Link) |
| Interactive GDB, MCU-Link | **F5** → `hello_* (Debug SWD, MCU-Link)` | Same session on an MCU-Link |
| Live SWD trace | `ea3000-flash trace --run-ram <elf>` | Free-run; print `trace_log` lines |

Do not `program-boot` or `flash_example.sh` a Debug image; those write Release images to eFlash. Deep sleep with eFlash off makes SWD quiet until wake, so expect bursts of `trace_log` lines.

## Debug vs Release builds

|  | Release (default) | Debug |
| ----------- | --------------------------------- | ------------------------------------ |
| Flags | `-Os -DNDEBUG` | `-Og -g3 -DDEBUG` |
| Trace | `TRACE_ENABLED=0` | `TRACE_ENABLED=1` |
| Linker | `ea3000m_915_dk_flash.ld` (`0x9000…`) | `ea3000m_915_dk_ram_debug.ld` (`0x7000…`) |
| Build dir | `build/arm-examples` | `build/arm-examples-debug` |
| How to run | `flash_example.sh` → eFlash | **F5** → GDB `load` into RAM |

```bash
BUILD_TYPE=Debug ./scripts/build_examples.sh
```

Debug runs from RAM because flash breakpoints need J-Link “Unlimited Flash Breakpoints”. A base J-Link on a generic Cortex-M0+ fails with *No more breakpoint resources left*.

## Interactive GDB (cortex-debug)

1. Build the Debug image.
2. Attach the probe (on WSL 2: `usbipd attach --wsl`).
3. **Run and Debug** → `hello_led (Debug SWD)` for a J-Link, or `hello_led (Debug SWD, MCU-Link)` for an MCU-Link → **F5**.

J-Link launches use the J-Link GDB server; MCU-Link launches use pyOCD. Both power the SRAM banks, set `M0_ALIAS` to RAM (`0x3`), `load` the ELF into RAM, and stop at `main`.

If a session fails oddly, clear leftover breakpoints in the Breakpoints panel. On macOS, debug from the host editor window with J-Link installed natively.

## Live status: `ea3000-flash trace`

Stopping GDB often clears the RAM image; the LED may then blink from an older Release image in eFlash. Load once with `--run-ram`, then reconnect with plain `trace`. Ctrl+C stops only the host tracer.

```bash
# First time (or after power-cycle / GDB wipe): load + trace
ea3000-flash trace --run-ram build/arm-examples-debug/examples/hello_led/hello_led

# Later reconnects — image still in RAM:
ea3000-flash trace
# optional: --probe mcu-link --serial-number ID --swd-speed 500 --poll-hz 20
```

Stop any GDB session first. If `trace` reports missing markers, rerun with `--run-ram`.

| Example | Typical lines |
| ------------- | ------------------------------------ |
| `hello_led` | `hello_led start`, `blink` (~30 s; SWD may go quiet during deep sleep) |
| `hello_bme` | `hello_bme bme280` or `hello_bme bme688`, then `bme 23.4C 45RH 1013hPa` each sample |
| `hello_wakeup` | `wrx n=… addr=… key=… rssi=… blinks=…` on each wakeup |

## WRX near-real-time caveats

- Logging runs in the foreground wakeup callback (`on_wakeup`), not in the ISR.
- Between wakeups the chip is in deep sleep with eFlash off. SWD access can stall; the tracer retries.
- RSSI is a PF2/SNIR lookup estimate (`WrxRadio::rssi()`); `-100` means unavailable.
