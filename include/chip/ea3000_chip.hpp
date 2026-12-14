/*
 * Copyright (c) 2026 Everactive, Inc. All rights reserved.
 */

#ifndef EA3000_CHIP_HPP
#define EA3000_CHIP_HPP

#include <cstdint>
#include <cstddef>

/**
 * Public EA3000 chip façade for EA3000M-915-DK.
 *
 * Implementation lives in the precompiled libsoc_ea3000.a. Customer code
 * must not include private SOC register headers.
 *
 * Low-power guidance: docs/low_power.md
 */
namespace ea3000
{

enum class Pin : uint8_t
{
    GPIO0 = 0,
    GPIO1 = 1,
    GPIO2 = 2,
    GPIO3 = 3,
    GPIO4 = 4,
    GPIO5 = 5,
    GPIO6 = 6,
    GPIO7 = 7,
    GPIO8 = 8,
    GPIO9 = 9,
    GPIO10 = 10,
    GPIO11 = 11,
    GPIO12 = 12,
    GPIO13 = 13,
    GPIO14 = 14,
    GPIO15 = 15,
};

/** Bring up clocks / PMU defaults needed for SDK examples. */
void chip_init();

/**
 * Supercap charge switch. chip_init() leaves charging disabled.
 * true clears the disable bit and sets the charge current to 16 mA.
 */
void scap_charge_enable(bool enable);

/** Power down unused SRAM banks for low idle current (keeps ~4 KiB). */
void minimize_sram_power();

/**
 * Park GPIOs for low power on the EA3000M-915-DK.
 * GPIO0–3, GPIO5, and GPIO15 driven low (GPIO15: pull-down, LED off).
 * GPIO4 and GPIO8–13 driven high (populated 10 MΩ pull-ups).
 * GPIO6 (button buffer), GPIO7 (bootstrap pull-up), and GPIO14 (RF_SW1) are left untouched.
 */
void park_gpios_for_sleep();

void gpio_make_output(Pin pin);
void gpio_make_input(Pin pin);
void gpio_set(Pin pin);
void gpio_clear(Pin pin);
bool gpio_read(Pin pin);

enum class GpioEdge : uint8_t
{
    Rising = 1,
    Falling = 2,
    Both = 3,
};

/** Edge callback. Runs in GPIO ISR context after flash is powered back on. */
using GpioCallback = void (*)(void *context);

/**
 * Subscribe one pin to a GPIO edge interrupt (NVIC line 0).
 * The pin should already be an input. A later call replaces the previous pin.
 */
void gpio_subscribe(Pin pin, GpioEdge edge, GpioCallback callback, void *context);

/* -------------------------------------------------------------------------- */
/* Sleep                                                                      */
/* -------------------------------------------------------------------------- */

enum class SleepMode : uint8_t
{
    Normal = 0, /**< WFE without SLEEPDEEP */
    Deep = 1,   /**< Cortex-M SLEEPDEEP + WFE */
};

enum class FlashPolicy : uint8_t
{
    KeepOn = 0,   /**< Leave eFlash powered during wait */
    PowerOff = 1, /**< Gate eFlash (requires ea3000m_915_dk::use_ram_vectors()) */
};

/**
 * Sleep for approximately ``ms`` milliseconds.
 *
 * If a registered sleep blocker is active and ``mode``/``flash`` would enter
 * deep flash-off idle, the request is downgraded to Normal + KeepOn and this
 * returns false. Product UART code uses this; see docs/low_power.md.
 *
 * @return true if the requested mode/policy were used; false if downgraded.
 */
bool sleep_for(uint32_t ms, SleepMode mode, FlashPolicy flash = FlashPolicy::KeepOn);

/**
 * Wait for a wake event (WFE). Same blocker downgrade rules as sleep_for.
 * @return true if the requested mode/policy were used; false if downgraded.
 */
bool wait_for_event(SleepMode mode, FlashPolicy flash = FlashPolicy::KeepOn);

/**
 * Delay helper. ``ms >= 5000`` uses Deep + FlashOff (unless a sleep blocker
 * forces Normal + KeepOn). Shorter delays use timer1 busy-wait on the 16 kHz
 * domain so an armed deadline_arm() keeps running.
 */
void sleep_ms(uint32_t ms);

/** Return true if any registered blocker currently forbids Deep+FlashOff. */
bool sleep_deep_flash_off_blocked();

using SleepBlocker = bool (*)(void *ctx);

/** Register a blocker; ``fn`` returning true blocks Deep+FlashOff. */
void register_sleep_blocker(SleepBlocker fn, void *ctx);

void unregister_sleep_blocker(SleepBlocker fn, void *ctx);

/* -------------------------------------------------------------------------- */
/* Clocks                                                                     */
/* -------------------------------------------------------------------------- */

enum class ClockSource : uint8_t
{
    Xtal = 0,  /**< ~32.768 kHz crystal (chip_init default) */
    LsFll = 1, /**< Low-speed FLL (~196.6 kHz–1.016 MHz; mult 6..31) */
    HsFll = 2, /**< High-speed FLL (~2–10 MHz; mult >= 32) */
};

/** Switch clk_sys; source must already be running/locked. */
bool clk_select(ClockSource src);

/** Enable and lock LS-FLL at ``hz`` (clamped to 196608..1015808). */
bool clk_enable_ls_fll(uint32_t hz);

/** Enable and lock HS-FLL at ``hz`` (clamped to ~2e6..10e6). */
bool clk_enable_hs_fll(uint32_t hz);

void clk_disable_ls_fll();
void clk_disable_hs_fll();

ClockSource clk_source();

/** Best-effort clk_sys frequency in Hz (XTAL / FLL multiplier). */
uint32_t clk_sys_hz();

/**
 * Route clk_sys onto GPIO6 and GPIO7 (PIN_FUNC_1) for a scope / frequency
 * counter. This is the normal-mode observe path — DFT PIN_FUNC_7 on GPIO0/1
 * is not available outside DFT. Call after park_gpios_for_sleep() (which
 * leaves 6/7 alone). Disable restores both pins as GPIO inputs (bootstrap).
 */
void clk_out_dig_sys(bool enable);

/**
 * Switch the CPU clock to the 1 MHz FLL (active peripheral path).
 * Equivalent to clk_enable_ls_fll(1000000) + clk_select(LsFll).
 */
void clk_run_from_fll();

/* -------------------------------------------------------------------------- */
/* SRAM (2 KB firmware mask bits)                                             */
/* -------------------------------------------------------------------------- */

/** Firmware mask granularity (physical banks may be 8 KiB — see docs). */
constexpr unsigned kSramBankBytes = 2048u;
constexpr unsigned kSramTotalBytes = 128u * 1024u;

/** Mask with bits [0 .. ceil(keep_bytes/2KiB)) set (lowest banks). */
uint64_t sram_mask_keep_bytes(uint32_t keep_bytes);

/** Absolute power-enable mask (1 = powered). Data in cleared bits is lost. */
void sram_set_power_mask(uint64_t powered_2kb_mask);
uint64_t sram_get_power_mask();
void sram_power_on(uint64_t mask);
void sram_power_off(uint64_t mask);

/**
 * Per-bank retention (MEM_EN_RTN). Do **not** enable retention on banks that
 * still hold stack, .data, vectors, or executing code — that puts them in
 * PB-RET and the CPU will stall. Deep sleep already applies automatic
 * all-bank retention (AB-RET) in hardware.
 */
void sram_retention_enable(uint64_t mask);
void sram_retention_disable(uint64_t mask);
uint64_t sram_get_retention_mask();

/* -------------------------------------------------------------------------- */
/* Peripheral power gating                                                    */
/* -------------------------------------------------------------------------- */

enum class Peripheral : uint8_t
{
    Uart0 = 0,
    Spi0,
    Spi1,
    Watchdog,
    Timer0,
    Timer1,
    Timer2,
    Timer3,
    Eflash,
    Wrx,
    SpiSlave0,
};

void peripheral_power_on(Peripheral p);
void peripheral_power_off(Peripheral p);

/* -------------------------------------------------------------------------- */
/* Timing / load rail / SPI0                                                  */
/* -------------------------------------------------------------------------- */

/**
 * Wall-clock period helper (timer0). Arm once, do work (using sleep_ms), then wait.
 * Short sleep_ms uses timer1 so it does not disturb the armed deadline.
 */
void deadline_arm(uint32_t duration_ms);
void deadline_wait();

/** Enable or disable the 1.8 V load rail (external components). */
void load_rail_enable(bool enable);

/** SPI0 — used by the EA3000M-915-DK BME280/BME688 (primary CS). */
void spi0_init();
void spi0_cs_assert();
void spi0_cs_deassert();

/**
 * SPI adapter usable as the `SPI` template argument for devices/bme280.hpp
 * (requires write() / exchange() matching soc spi).
 */
struct Spi0Bus
{
    void write(uint8_t const *p_out, unsigned int count) const;
    void exchange(uint8_t const *p_out, uint8_t *p_in, unsigned int count) const;
};

Spi0Bus &spi0();

} // namespace ea3000

#endif
