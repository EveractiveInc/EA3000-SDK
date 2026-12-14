/*
 * Copyright (c) 2026 Everactive, Inc. All rights reserved.
 */

/**
 * hello_low_power — exercise sleep / clocks / SRAM / optional WRX path from config.hpp.
 *
 * Release: flash_example.sh hello_low_power
 * Debug:   ea3000-flash trace --run-ram build/arm-examples-debug/examples/hello_low_power/hello_low_power
 */
#include "board/ea3000m_915_dk_devkit.hpp"
#include "board/ea3000m_915_dk_runtime.hpp"
#include "chip/ea3000_chip.hpp"
#include "chip/ea3000_wrx.hpp"
#include "config.hpp"
#include "trace.h"

namespace
{

constexpr bool kWrxPathEnabled =
    hello_lp::kEnableWrxPassivePath || hello_lp::kEnableWrxActivePath;

struct WakeupAction
{
    uint8_t key_id;
    uint8_t num_blinks;
};

constexpr WakeupAction ACTION_TABLE[] = {
    {1, 1},
    {2, 2},
    {3, 3},
    {4, 4},
    {5, 5},
};

ea3000::WrxRadio *g_wrx = nullptr;
uint32_t g_wakeup_count = 0;

const char *clock_name(ea3000::ClockSource s)
{
    switch (s)
    {
    case ea3000::ClockSource::Xtal:
        return "XTAL";
    case ea3000::ClockSource::LsFll:
        return "LS";
    case ea3000::ClockSource::HsFll:
        return "HS";
    }
    return "?";
}

uint8_t lookup_blinks(uint8_t key_id)
{
    for (const auto &entry : ACTION_TABLE)
    {
        if (entry.key_id == key_id)
        {
            return entry.num_blinks;
        }
    }
    return 0;
}

void on_wakeup(void * /*ctx*/)
{
    if (g_wrx == nullptr)
    {
        return;
    }
    const uint8_t key = g_wrx->key_id();
    const uint8_t blinks = lookup_blinks(key);
    ++g_wakeup_count;
    /* Log in foreground callback — keep ISR path light. */
    trace_log("wrx n=%u addr=%u key=%u rssi=%d blinks=%u", g_wakeup_count,
              (uint32_t)g_wrx->short_addr(), (uint32_t)key, (uint32_t)(int32_t)g_wrx->rssi(),
              (uint32_t)blinks);
    if (blinks > 0)
    {
        ea3000m_915_dk::blink_led(blinks);
    }
}

void apply_sram_preset()
{
    const uint32_t keep = hello_lp::sram_keep_bytes(hello_lp::kSramPreset);
    const uint64_t mask = ea3000::sram_mask_keep_bytes(keep);

    /*
     * Firmware MEM_EN_RTN (PB-RET) on live banks stalls the CPU. Product code
     * clears retention and power-gates unused banks; deep sleep uses HW AB-RET.
     * kEnableRetentionOnKeptBanks is ignored if true (see docs/low_power.md).
     */
    ea3000::sram_retention_disable(~0ull);
    if (hello_lp::kEnableRetentionOnKeptBanks)
    {
        trace_log("rtn-on-kept ignored (would hang)");
    }

    ea3000::sram_set_power_mask(mask);
    const uint64_t rd = ea3000::sram_get_power_mask();
    trace_log("sram keep=%uKB want=0x%x got=0x%x", keep / 1024u, (uint32_t)mask,
              (uint32_t)rd);
    (void)keep;
    (void)rd;
}

/** Select kActiveClock and power down the unused FLL(s). */
void apply_active_clock()
{
    using ea3000::ClockSource;
    switch (hello_lp::kActiveClock)
    {
    case ClockSource::LsFll:
    {
        const bool ok = ea3000::clk_enable_ls_fll(hello_lp::kLsFllHz);
        if (ok)
        {
            (void)ea3000::clk_select(ClockSource::LsFll);
        }
        ea3000::clk_disable_hs_fll();
        /* On lock fail we remain on XTAL (~32768 Hz) — matches a "stuck at 32k" scope. */
        trace_log("ls_fll en=%u want=%u got=%u", (uint32_t)ok, hello_lp::kLsFllHz,
                  ea3000::clk_sys_hz());
        (void)ok;
        break;
    }
    case ClockSource::HsFll:
        (void)ea3000::clk_enable_ls_fll(hello_lp::kLsFllHz);
        if (ea3000::clk_enable_hs_fll(hello_lp::kHsFllHz))
        {
            (void)ea3000::clk_select(ClockSource::HsFll);
        }
        /* Isolate HS draw: LS was only needed to bring the HS FLL up. */
        ea3000::clk_disable_ls_fll();
        break;
    case ClockSource::Xtal:
        (void)ea3000::clk_select(ClockSource::Xtal);
        ea3000::clk_disable_ls_fll();
        ea3000::clk_disable_hs_fll();
        break;
    }
    const char *name = clock_name(ea3000::clk_source());
    const uint32_t hz = ea3000::clk_sys_hz();
    trace_log("clk %s hz=%u", name, hz);
    (void)name;
    (void)hz;
}

void prepare_for_deep_sleep()
{
    (void)ea3000::clk_select(ea3000::ClockSource::Xtal);
    ea3000::clk_disable_ls_fll();
    ea3000::clk_disable_hs_fll();
    trace_log("deep: parked XTAL");
}

/**
 * Normal in this example = active idle (CPU busy-waits on timer1) at
 * kActiveClock. Cortex WFE without SLEEPDEEP often looks like Deep on the
 * ammeter here because the SoC still drops off the FLL; busy-wait keeps
 * clk_sys live so XTAL / LS / HS and Normal vs Deep are visible.
 *
 * sleep_ms(ms>=5000) would enter Deep+FlashOff — chunk below that threshold.
 */
void active_idle_ms(uint32_t ms)
{
    while (ms > 0u)
    {
        const uint32_t chunk = (ms > 1000u) ? 1000u : ms;
        ea3000::sleep_ms(chunk);
        ms -= chunk;
    }
}

void run_idle_window()
{
    if (hello_lp::kSleepMode == ea3000::SleepMode::Normal)
    {
        trace_log("idle active clk=%u", ea3000::clk_sys_hz());
        active_idle_ms(hello_lp::kSleepMs);
        return;
    }

    prepare_for_deep_sleep();
    const bool ok = ea3000::sleep_for(hello_lp::kSleepMs, ea3000::SleepMode::Deep,
                                        hello_lp::kFlashPolicy);
    (void)ok;
    trace_log("idle deep ok=%u", (uint32_t)ok);
}

void enable_wrx_path(ea3000::WrxRadio &wrx, uint16_t short_addr)
{
    g_wrx = &wrx;
    wrx.init();
    wrx.set_short_addr(short_addr);
    wrx.set_callback(on_wakeup, nullptr);
    /* Program the front end while WRX is still off, then arm the receiver. */
    if (hello_lp::kEnableWrxActivePath)
    {
        wrx.set_rf_path(ea3000::WrxRfPath::LnaFirst);
        trace_log("wrx path=active(LNA) addr=%u", (uint32_t)short_addr);
    }
    else
    {
        wrx.set_rf_path(ea3000::WrxRfPath::RectifierFirst);
        trace_log("wrx path=passive(rect) addr=%u", (uint32_t)short_addr);
    }
    wrx.enable_rx(ea3000::WrxRxMode::AddressedPacket);
}

} // namespace

int main()
{
    ea3000m_915_dk::use_ram_vectors();
    ea3000::chip_init();
    if (hello_lp::kEnableScapCharge)
    {
        ea3000::scap_charge_enable(true);
    }
    trace_init();

    uint16_t short_addr = 7;
    if (kWrxPathEnabled)
    {
        ea3000m_915_dk::configure_addr_bootstraps();
        short_addr = ea3000m_915_dk::short_addr_from_bootstraps();
    }

    /* Park after optional bootstrap read — GPIO6/7 are only needed at boot. */
    ea3000m_915_dk::park_gpios_for_sleep();
    ea3000m_915_dk::init_led();

    /* After park: GPIO6/7 ← clk_sys (PIN_FUNC_1). Disabled when WRX is on. */
    ea3000::clk_out_dig_sys(hello_lp::kClkOutDigSys);

    apply_sram_preset();
    apply_active_clock();

    if (hello_lp::kGateSpi0WhenIdle)
    {
        ea3000::peripheral_power_off(ea3000::Peripheral::Spi0);
    }

    trace_log("hello_low_power start clkout=%u wrx=%u", (uint32_t)hello_lp::kClkOutDigSys,
              (uint32_t)kWrxPathEnabled);
    ea3000m_915_dk::blink_led(2, 60, 250);

    if (kWrxPathEnabled)
    {
        ea3000::WrxRadio wrx;
        enable_wrx_path(wrx, short_addr);
        /* Match timed Deep idle: park FLLs before the WRX event loop. */
        prepare_for_deep_sleep();
        ea3000::run_event_loop();
        return 0;
    }

    apply_active_clock();

    uint32_t wake = 0;
    while (true)
    {
        if (hello_lp::kBlinkEachWake)
        {
            ea3000m_915_dk::led_on();
            ea3000::sleep_ms(150);
            ea3000m_915_dk::led_off();
            apply_active_clock();
        }

        run_idle_window();
        ++wake;
        apply_active_clock();
        trace_log("wake n=%u clk=%u", wake, ea3000::clk_sys_hz());
        (void)wake;
    }
    return 0;
}
