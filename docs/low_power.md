# Low-power programming

APIs are in [`include/chip/ea3000_chip.hpp`](../include/chip/ea3000_chip.hpp). The example is [`examples/hello_low_power/`](../examples/hello_low_power/), tuned through `config.hpp`.

## Measure one knob at a time

The stock `config.hpp` is the baseline: both wakeup-receiver (WRX) path flags false, `kSleepMode = Deep`, `kFlashPolicy = PowerOff`, `kSleepMs = 30000`, `kSramPreset = Keep8KB`. The status LED blinks twice at boot. With `kBlinkEachWake` true, it also lights for 150 ms at each wake. Each 30 s deep-sleep window is the current to compare.

Measure a Release image with the debugger not halted. Expected direction of the idle current, with every other knob at its stock value:

| Change | Idle current |
| -------------------------------------------- | ------------------------------------ |
| Baseline | Lowest in this example |
| `kSleepMode = Normal` | Higher. `kFlashPolicy` applies only to Deep |
| `kActiveClock` = `Xtal`, `LsFll`, or `HsFll` (needs `kSleepMode = Normal`) | Lowest on `Xtal` (32 kHz), higher on `LsFll` (0.2–1 MHz), highest on `HsFll` (up to 10 MHz) |
| `kSramPreset = AllOn` | Higher than `Keep8KB` |
| `kClkOutDigSys = true` | Extra pin load, and GPIO6/GPIO7 stop working as button and straps. Leave false |
| Either WRX path flag true | Radio idle; `kSleepMs` and `kSleepMode` are ignored. Leave both false for the rows above |
| `kEnableScapCharge = true` | Supercap charges at 16 mA. Stock is false, matching `chip_init()` |

For a Debug `--run-ram` session, first set `kSramPreset` to `Keep32KB` in both the `DEBUG` and Release branches; `Keep8KB` can kill the RAM image. Do not measure current on a Debug image: it runs from RAM and `run-ram` powers on extra static random-access memory (SRAM) banks.

Leave `kEnableRetentionOnKeptBanks` false. Firmware retention on banks that hold stack or code stalls the CPU, and Deep sleep already uses hardware retention.

## Sleep

| API | Behavior |
| ---------------------------- | ------------------------------------ |
| `sleep_for(ms, mode, flash)` | Timed sleep; returns `false` if a **sleep blocker** forced a downgrade |
| `wait_for_event(mode, flash)` | Single WFE with the same policy |
| `sleep_ms(ms)` | `ms >= 5000` → Deep + FlashOff (unless blocked); shorter → timer1 wait |

`SleepMode::Deep` sets Cortex-M `SLEEPDEEP`. `FlashPolicy::PowerOff` gates eFlash around WFE and requires RAM vectors (`ea3000m_915_dk::use_ram_vectors()`).

### Sleep blockers

With `register_sleep_blocker(fn, ctx)`, if `fn` returns true, Deep with flash off is downgraded to Normal with flash on.

## Clocks

| Source | Typical use | API |
| -------------------------------------------- | ------------------------- | ------------------------------------ |
| Crystal (XTAL, ~32.768 kHz) | Idle after `chip_init` | `clk_select(Xtal)` |
| Low-speed frequency-locked loop (LS-FLL), 196608–1015808 Hz | SPI / light work | `clk_enable_ls_fll(hz)` then `clk_select(LsFll)` |
| High-speed FLL (HS-FLL), ~2–10 MHz | Fast paths / UART ~115200 | `clk_enable_hs_fll(hz)` then `clk_select(HsFll)` |

**Oscilloscope check:** set `kClkOutDigSys` to route clk_sys to GPIO6 and GPIO7 (`clk_out_dig_sys`, `PIN_FUNC_1`). Probe either pin during Normal idle and expect `kLsFllHz`, `kHsFllHz`, or 32768 Hz, matching `kActiveClock`.

Hardware switches to the crystal when entering Deep sleep. `hello_low_power` also disables both FLLs before Deep and restores `kActiveClock` after wake.

Cortex `WFE` without `SLEEPDEEP` still drops the FLL to the crystal on this chip. So in `hello_low_power`, `kSleepMode = Normal` is active idle: the CPU busy-waits on a timer at `kActiveClock`, which keeps clock deltas visible. Flash stays on in active idle.

### Try it: Normal vs Deep, or XTAL vs LS vs HS

Set `kBlinkEachWake = false`. Rebuild and flash Release after each change, and measure the 30 s idle window.

**Mode (keep** `kActiveClock = LsFll` **or** `HsFll`**):**

```cpp
constexpr ea3000::SleepMode kSleepMode = ea3000::SleepMode::Normal; // high
constexpr ea3000::SleepMode kSleepMode = ea3000::SleepMode::Deep;   // low
```

**Clock (keep** `kSleepMode = Normal`**):**

```cpp
constexpr ea3000::ClockSource kActiveClock = ea3000::ClockSource::Xtal;
// then LsFll, then HsFll
```

LS min vs max: `kLsFllHz = 196608` vs `1015808` with `kSleepMode = Normal`.
HS min vs max: `kHsFllHz = 1e06` vs `10e6` with `kSleepMode = Normal`.

### WRX passive vs active path

The passive-path and active-path flags (enable at most one) turn on addressed WRX receive, as in `hello_wakeup`. Active programs the LNA char table and drives GPIO14 high. Passive restores the rectifier profile and drives GPIO14 low.

In that mode `kSleepMs` and `kSleepMode` are ignored. Do not combine with `kClkOutDigSys`; the address straps and button use GPIO6 and GPIO7.

## SRAM

Physical banks are 8 KiB, and enabling any 2 KiB slice powers the whole bank. Presets therefore start at `Keep8KB`.

| API | Notes |
| ------------------------------------------ | ------------------------------------ |
| `sram_mask_keep_bytes(n)` | Bits for the lowest `ceil(n/2048)` banks |
| `sram_set_power_mask` / `sram_get_power_mask` | Absolute enable mask (cleared bits **lose data**); writes are two 32-bit stores |
| `sram_power_on` / `sram_power_off` | Incremental |
| `sram_retention_*` | Firmware `MEM_EN_RTN` (PB-RET). Never enable on banks that hold stack, `.data`, vectors, or running code; the core stalls. Deep sleep already uses all-bank retention (AB-RET) |

`minimize_sram_power()` requests about 4 KiB in the mask (one 8 KiB physical bank) and clears retention.

## Try it: compare SRAM power (AllOn vs Keep8KB)

Rebuild and flash Release after each change, and leave the clock, sleep, and flash knobs unchanged.

1. In `config.hpp`, set `constexpr SramPreset kSramPreset = SramPreset::AllOn;`. With `kBlinkEachWake = false`, measure the 30 s deep-sleep window; LED and active time swamp the SRAM delta.
2. Set `kSramPreset = SramPreset::Keep8KB` (the stock value) and measure again. Expect lower current than step 1.

`Keep64KB` and `Keep32KB` are also available.
