/*
 * Copyright (c) 2026 Everactive, Inc. All rights reserved.
 */

/**
 * hello_wakeup — WRX wakeup + address bootstraps + key_id → LED blinks.
 *
 *   GPIO6/GPIO7 bootstraps select short address {7,1,2,3}
 *   WRX key_id 1..5 → that many LED blinks on GPIO15
 *
 * Idle uses deep sleep with eFlash off + SRAM minimize (same as hello_led).
 *
 * Debug builds trace short_addr / key_id / rssi / blinks on each wakeup
 * (see docs/debugging.md). Expect burst lines on wake, not continuous idle
 * streaming — the node sleeps between WRX events.
 */
#include "board/ea3000m_915_dk_devkit.hpp"
#include "board/ea3000m_915_dk_runtime.hpp"
#include "chip/ea3000_chip.hpp"
#include "chip/ea3000_wrx.hpp"
#include "trace.h"

namespace
{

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

} // namespace

int main()
{
    ea3000m_915_dk::use_ram_vectors();
    ea3000::chip_init();
    trace_init();

    ea3000m_915_dk::configure_addr_bootstraps();
    const uint16_t short_addr = ea3000m_915_dk::short_addr_from_bootstraps();

    /* Park after bootstrap read — GPIO6/7 are only needed at boot. */
    ea3000m_915_dk::park_gpios_for_sleep();
#ifndef DEBUG
    ea3000m_915_dk::minimize_sram_power();
#endif
    ea3000m_915_dk::init_led();

    ea3000::WrxRadio wrx;
    g_wrx = &wrx;

    wrx.init();
    wrx.set_short_addr(short_addr);
    wrx.set_callback(on_wakeup, nullptr);
    wrx.enable_rx(ea3000::WrxRxMode::AddressedPacket);

    trace_log("hello_wakeup addr=%u", (uint32_t)short_addr);
    ea3000m_915_dk::blink_led(2); /* startup indicator */
    ea3000::run_event_loop();
    return 0;
}
