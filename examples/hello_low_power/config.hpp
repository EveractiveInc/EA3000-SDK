/*
 * Copyright (c) 2026 Everactive, Inc. All rights reserved.
 */

/**
 * hello_low_power — flip these flags, rebuild, flash or run-ram.
 * See docs/low_power.md for SRAM / clock / sleep rules.
 */
#ifndef HELLO_LOW_POWER_CONFIG_HPP
#define HELLO_LOW_POWER_CONFIG_HPP

#include "chip/ea3000_chip.hpp"

namespace hello_lp
{

enum class SramPreset
{
    AllOn,
    Keep64KB,
    Keep32KB,
    Keep8KB, /* minimum: physical banks are 8 KiB */
};

/*
 * Checked-in default is Keep8KB (lowest power: one 8 KiB physical bank).
 * Release LO_RAM is 6 KiB, so a flash image fits. Debug --run-ram does not:
 * the image lives in RAM, so raise both branches to Keep32KB before tracing.
 * For ammeter A/B tests use Release and compare AllOn vs Keep8KB.
 */
#ifdef DEBUG
constexpr SramPreset kSramPreset = SramPreset::Keep8KB;
#else
constexpr SramPreset kSramPreset = SramPreset::Keep8KB;
#endif

/**
 * Must stay false. Setting true used to call sram_retention_enable() on kept
 * banks (PB-RET) and hang the CPU; the example now ignores true and logs a
 * warning. Deep sleep already applies automatic hardware retention (AB-RET).
 */
constexpr bool kEnableRetentionOnKeptBanks = false;

/* chip_init() leaves supercap charging off. true enables it at 16 mA. */
constexpr bool kEnableScapCharge = false;

/*
 * Clock (Xtal vs LsFll vs HsFll) and Normal vs Deep:
 *   - Normal = active idle (CPU busy-waits) at kActiveClock — FLL stays live.
 *     kActiveClock settings are Xtal, LsFll, HsFll
 *   - Deep = park Xtal, disable FLLs, SLEEPDEEP + WFE (kFlashPolicy applies).
 *   - Swap only one knob at a time. FLL defaults are maxima for a clear delta.
 */
constexpr ea3000::ClockSource kActiveClock = ea3000::ClockSource::LsFll;
/* LS valid: 196608..1015808 (mult 6..31). */
constexpr uint32_t kLsFllHz = 1015808u; 
constexpr uint32_t kHsFllHz = 10000000u; 

constexpr ea3000::SleepMode kSleepMode = ea3000::SleepMode::Deep;
constexpr ea3000::FlashPolicy kFlashPolicy = ea3000::FlashPolicy::PowerOff;
constexpr uint32_t kSleepMs = 30000u;

constexpr bool kGateSpi0WhenIdle = true;
constexpr bool kBlinkEachWake = true;

/*
 * Scope probe: GPIO6 and GPIO7 = clk_sys (PIN_FUNC_1, normal mode — not DFT).
 * Measure during Normal active-idle. Adds some load; overrides addr bootstraps.
 * Do not combine with WRX path flags (those need GPIO6/7 as address bootstraps).
 */
constexpr bool kClkOutDigSys = false;

/*
 * WRX front-end (GPIO14 / RF_SW1). Enable at most one.
 *   Passive → RectifierFirst (rectifier profile, GPIO14 low)
 *   Active → LnaFirst (LNA char table: gain 7, bias generator tied on,
 *            ADC ring on, GPIO14 high)
 * Either true: addressed WRX RX like hello_wakeup, idle via run_event_loop
 * (Deep + flash-off; ignores kSleepMode / timed kSleepMs). Wake = key_id blinks.
 */
constexpr bool kEnableWrxPassivePath = false;
constexpr bool kEnableWrxActivePath = false;

static_assert(!(kEnableWrxPassivePath && kEnableWrxActivePath),
              "enable at most one of kEnableWrxPassivePath / kEnableWrxActivePath");
static_assert(!(kClkOutDigSys && (kEnableWrxPassivePath || kEnableWrxActivePath)),
              "kClkOutDigSys conflicts with WRX address bootstraps on GPIO6/7");

inline uint32_t sram_keep_bytes(SramPreset p)
{
    switch (p)
    {
    case SramPreset::AllOn:
        return ea3000::kSramTotalBytes;
    case SramPreset::Keep64KB:
        return 64u * 1024u;
    case SramPreset::Keep32KB:
        return 32u * 1024u;
    case SramPreset::Keep8KB:
        return 8u * 1024u;
    }
    return 8u * 1024u;
}

} // namespace hello_lp

#endif
