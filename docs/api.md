# EA3000 API (1.0.0)

These are the public calls in `lib/libsoc_ea3000.a`. The archive also holds private objects; use only the calls on this page. Link `ea3000::soc` through `cmake/Ea3000SdkImported.cmake`.

Bring-up, GPIO, sleep, clock, SRAM, and peripheral calls are declared in [`include/chip/ea3000_chip.hpp`](../include/chip/ea3000_chip.hpp). Their effect on current is in Section 7, [Low-power programming](low_power.md). Board pin levels are in Section 6, [EA3000M-915-DK Pinout](ea3000m_915_dk_pinout.md).

Deep sleep with `FlashPolicy::PowerOff` requires `ea3000m_915_dk::use_ram_vectors()` first.

## Bring-up

Every hello calls these.

| Call | Purpose |
| --------------------------- | ------------------------------------ |
| `chip_init()` | Clock and power-management unit (PMU) defaults. Leaves the crystal selected and supercap charging off. |
| `scap_charge_enable(enable)` | Turn supercap charging on (16 mA) or off. Call after `chip_init()`. |
| `park_gpios_for_sleep()` | Drives parked pins to the kit resistor levels and leaves GPIO6, GPIO7, and GPIO14 alone. |
| `minimize_sram_power()` | Keep the lowest SRAM bank (the mask requests about 4 KiB; the physical bank is 8 KiB) and clear firmware retention. |

The same park and SRAM helpers are in `ea3000m_915_dk::` ([`include/board/ea3000m_915_dk_runtime.hpp`](../include/board/ea3000m_915_dk_runtime.hpp)). The examples call that namespace because `use_ram_vectors()` lives there.

## GPIO

`Pin` is `GPIO0` through `GPIO15`.

| Call | Purpose |
| -------------------------------------------- | ------------------------------------ |
| `gpio_make_output` / `gpio_make_input` | Set direction. |
| `gpio_set` / `gpio_clear` / `gpio_read` | Drive or read one pin. |
| `gpio_subscribe(pin, edge, callback, context)` | One pin, one edge (`Rising`, `Falling`, or `Both`). A later call replaces the previous pin. The callback runs in the GPIO ISR after flash is powered back on. |

`hello_button` subscribes to GPIO6 falling and sleeps with `wait_for_event(Deep, PowerOff)` between presses.

## Sleep

| Call | Purpose |
| -------------------------------------------- | ------------------------------------ |
| `sleep_for(ms, mode, flash)` | Timed sleep. Returns false if a sleep blocker downgraded the request. |
| `wait_for_event(mode, flash)` | One WFE with the same policy. `hello_button` uses this. |
| `sleep_ms(ms)` | `ms >= 5000` uses Deep + flash off unless a blocker says otherwise. Shorter delays wait on timer1 so an armed deadline keeps running. |
| `register_sleep_blocker` / `unregister_sleep_blocker` | If the callback returns true, Deep + flash off is downgraded to Normal + flash on. |
| `sleep_deep_flash_off_blocked()` | True when a registered blocker currently forbids Deep + flash off. |

## Clocks

`hello_low_power` selects these from `config.hpp`.

| Call | Purpose |
| ---------------------------------------- | ------------------------------------ |
| `clk_enable_ls_fll(hz)` | Lock the low-speed FLL. Valid range is 196608–1015808 Hz. |
| `clk_enable_hs_fll(hz)` | Lock the high-speed FLL, about 2–10 MHz. |
| `clk_disable_ls_fll` / `clk_disable_hs_fll` | Stop that FLL. Deep sleep in `hello_low_power` disables both. |
| `clk_select(src)` | Switch `clk_sys` to `Xtal`, `LsFll`, or `HsFll`. The source must already be running. |
| `clk_source` / `clk_sys_hz` | Which source is selected, and the approximate frequency. |
| `clk_out_dig_sys(enable)` | Route `clk_sys` to GPIO6 and GPIO7. That replaces the button and the address straps. |
| `clk_run_from_fll()` | `clk_enable_ls_fll(1000000)` followed by `clk_select(LsFll)`. |

## SRAM

One firmware mask bit is 2 KiB. A physical bank is 8 KiB, so any slice keeps its whole bank on. Presets are in Section 7, [Low-power programming](low_power.md).

| Call | Purpose |
| -------------------------------------------- | ------------------------------------ |
| `sram_mask_keep_bytes(n)` | Mask with the lowest `ceil(n/2048)` bits set. |
| `sram_set_power_mask` / `sram_get_power_mask` | Absolute power mask. Cleared bits lose their data. |
| `sram_power_on` / `sram_power_off` | Add or remove bits. |
| `sram_retention_enable` / `sram_retention_disable` / `sram_get_retention_mask` | Firmware retention (`MEM_EN_RTN`). Leave this off on banks that hold stack, `.data`, vectors, or code. Deep sleep already uses hardware retention. |

## Peripheral power, timing, and SPI0

| Call | Purpose |
| -------------------------------------------- | ------------------------------------ |
| `peripheral_power_on` / `peripheral_power_off` | Gate one block. 1.0 examples use `Spi0` and `Wrx`. |
| `deadline_arm(ms)` / `deadline_wait()` | Timer0 period. `hello_bme` arms it, reads the sensor, then waits out the rest of the period. |
| `load_rail_enable(enable)` | 1.8 V rail for external parts. |
| `spi0_init` / `spi0_cs_assert` / `spi0_cs_deassert` | SPI0 and its chip-select. |
| `spi0()` | `Spi0Bus` passed into the BME drivers (`write` / `exchange`). |

`Peripheral` also names `Uart0`, `Spi1`, `Watchdog`, `Timer0`–`Timer3`, `Eflash`, and `SpiSlave0`. Those are power gates. 1.0 does not ship drivers or examples for them.

## WRX wakeup

Header: [`include/chip/ea3000_wrx.hpp`](../include/chip/ea3000_wrx.hpp). `hello_wakeup` is the demo. `hello_low_power` can enable one path from `config.hpp`; the stock file leaves both off.

| Call | Purpose |
| ---------------------------------------- | ------------------------------------ |
| `WrxRadio::init` | Start the wakeup radio. |
| `set_short_addr` / `short_addr` | Address filter. The kit reads this from GPIO7 and GPIO6. |
| `set_callback` | Foreground callback after a wake. |
| `enable_rx(mode)` | `AnyPacket`, `AddressedPacket`, or `AssociatedGateway`. The examples use `AddressedPacket`. |
| `reenable` | Listen again after a wake. |
| `key_id` / `rssi` / `seq_num` / `frame_counter` | Fields from the last wakeup. `rssi` is an estimate; -100 means unavailable. |
| `set_rf_path` | `RectifierFirst` restores the rectifier profile and leaves GPIO14 low. `LnaFirst` programs the LNA char table (gain 7, bias generator tied on, ADC ring on) and drives GPIO14 high. |
| `run_event_loop()` | Foreground loop that dispatches the callback. Does not return. |

The library calls `WrxRadio::save_frame_from_isr()` from its own ISR. Application code uses the getters above.

## EA3000M-915-DK helpers

Header: [`include/board/ea3000m_915_dk_devkit.hpp`](../include/board/ea3000m_915_dk_devkit.hpp), namespace `ea3000m_915_dk`.

| Call | Purpose |
| ---------------------------------------- | ------------------------------------ |
| `use_ram_vectors()` | Point VTOR at the RAM table. Required before flash-off sleep and before WRX. |
| `init_led` / `led_on` / `led_off` / `blink_led` | GPIO15, active high. |
| `configure_addr_bootstraps` | GPIO6 and GPIO7 as inputs. |
| `read_addr_bootstrap_index` | `(GPIO7 << 1) + GPIO6`, high = 1. |
| `short_addr_from_bootstraps` | Index into `PRESET_SHORT_ADDR` `{7, 1, 2, 3}`. |

`LED`, `ADDR_SEL_LO`, and `ADDR_SEL_HI` are the pin constants. Holding the button while the strap is read changes GPIO6.

## BME280 / BME688

Headers: [`include/board/ea3000m_915_dk_bme.hpp`](../include/board/ea3000m_915_dk_bme.hpp) and [`include/board/ea3000m_915_dk_bme280.hpp`](../include/board/ea3000m_915_dk_bme280.hpp). `hello_bme` is the demo. SPI0 chip-select is GPIO1.

| Call | Purpose |
| ------------------------------------------ | ------------------------------------ |
| `bme_init()` | Read chip ID `0xD0` and start a BME280 (`0x60`) or BME688 (`0x61`). |
| `bme_read(temperature, humidity, pressure)` | One measurement. Values use the BME280 Q formats. |
| `bme_name()` | `"bme280"`, `"bme688"`, or `"none"`. |

Only temperature, humidity, and pressure are implemented; the BME688 gas/VOC channel is not. These calls use the Bosch register drivers under `devices/`.

## Outside 1.0

- Evernet (MAC). Wakeup stops at `WrxRadio`.
- Production-module IEEE addressing. The kit strap table is the address map.
