# EA3000M-915-DK Pinout

General-purpose input/output (GPIO) numbers are EA3000 pins. GPIO8–GPIO14 and S2LP_GPIO-1–3 go to the module radio.

## Pin list

| Pin | Name | Description |
| -------- | --------------------- | ------------------------------------ |
| J1-1 | GPIO_5 (UART_RX) | UART data into the module |
| J1-3 | GPIO_4 (UART_TX) | UART data out of the module |
| J1-5 | GPIO_3 (SPI0_COPI) | Serial Peripheral Interface 0 (SPI0) data out of the module |
| J1-7 | GPIO_2 (SPI0_CIPO) | SPI0 data into the module |
| J1-9 | GPIO_0 (SPI0_SCLK) | SPI0 clock |
| J1-11 | GPIO_1 (SPI0_CS_N) | SPI0 chip-select, active low |
| J1-13 | GPIO_15 | EA3000 GPIO |
| J1-15 | GPIO_7 | EA3000 GPIO |
| J1-17 | GPIO_6 | EA3000 GPIO |
| J2-1 | VCAP | Short-term energy-storage capacitance. Nominal 2.5 V, maximum 2.75 V |
| J2-3 | SCAP | Long-term energy-storage supercapacitor. Maximum 2.75 V |
| J2-7 | VIN_PV | Photovoltaic harvesting input. Maximum 2.75 V |
| J2-9 | VIN_TEG | Thermoelectric-generator harvesting input |
| J2-11 | Reserved | Leave floating |
| J2-13 | Reserved | Leave floating |
| J2-15 | V1P8_LOAD | 1.8 V load-switched output for sensors and an external MCU |
| J2-17 | VREG_1P8 | Always-on 1.8 V regulated supply |
| J2-19 | PWR_READY | Module power-good. Gates the power LED |
| J3-1 | GPIO_14 (RF_SW1) | RF switch. Low selects the rectifier path, high the LNA path |
| J3-3 | GPIO_13 (S2LP_SDN) | Radio shutdown |
| J3-5 | GPIO_11 (SPI1_COPI) | SPI1 data out of the module |
| J3-7 | GPIO_10 (SPI1_CIPO) | SPI1 data into the module |
| J3-9 | GPIO_8 (SPI1_SCLK) | SPI1 clock |
| J3-11 | GPIO_9 (SPI1_CS_N) | SPI1 chip-select, active low |
| J3-13 | GPIO_12 (S2LP_GPIO-0) | S2-LP GPIO |
| J3-15 | S2LP_GPIO-1 | S2-LP GPIO |
| J3-17 | S2LP_GPIO-2 | S2-LP GPIO |
| J3-19 | S2LP_GPIO-3 | S2-LP GPIO |
| J4-2 | SWDIO | Serial Wire Debug (SWD) data |
| J4-4 | SWDCLK | SWD clock |
| J4-10 | NRST | Module reset, active low |

J2 even pins are ground. J4 is the keyed SWD connector. Jumpers and lab-supply steps are in Section 1.2, Power.

## DK function

| Function | Pin | Notes |
| ---------------------- | --------------- | ------------------------------------ |
| Status LED | GPIO15 | Active high |
| Power LED | USB VBUS | Gated by PWR_READY |
| Button and address LO | GPIO6 | Through U2, an SN74AUP1G17 non-inverting Schmitt buffer. Also the address-strap LO input in `hello_wakeup`; holding the button at boot changes the address |
| Address HI | GPIO7 | R8 pull-up |
| RF switch | GPIO14 | `RF_SW1`. Passive (rectifier first) drives it low, active (LNA first) high |
| BME280 or BME688 | SPI0 | Chip-select GPIO1. Register `0xD0` reads `0x60` (BME280) or `0x61` (BME688) |
| Clock observe | GPIO6 and GPIO7 | `clk_out_dig_sys` in `hello_low_power` drives clk_sys on both pins. Remove J9 while probing |
| User-button jumper | J9 | Leave installed unless probing GPIO6 or GPIO7 |

## Default hello world levels

`ea3000::park_gpios_for_sleep()` matches the board resistors:

- Driven low: GPIO0–3, GPIO5, GPIO15.
- Driven high: GPIO4 and GPIO8–13.
- Left alone: GPIO6, GPIO7, GPIO14.
