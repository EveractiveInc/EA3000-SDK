# Changelog

## 1.0.0

First public SDK for the EA3000 on the EA3000M-915-DK.

- Final EA3000M-915-DK GPIO map (LED, button, address straps, RF switch, BME, park levels).
- Examples: `hello_led`, `hello_button`, `hello_bme`, `hello_wakeup`, `hello_low_power`.
- Prebuilt `libsoc_ea3000.a` with the `ea3000::` façade, including GPIO edge wake. Call list: `docs/api.md`.
- SWD flash and live trace with `ea3000-flash` / `ea3000-sign`.
- The Evernet MAC is not included. WRX wakeup is `hello_wakeup`.
