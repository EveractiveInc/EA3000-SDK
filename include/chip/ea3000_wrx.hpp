/*
 * Copyright (c) 2026 Everactive, Inc. All rights reserved.
 */

#ifndef EA3000_WRX_HPP
#define EA3000_WRX_HPP

#include <cstdint>

/**
 * Public WRX (passive wakeup radio) façade.
 * Backed by private SOC/WRX drivers inside libsoc_ea3000.a.
 */
namespace ea3000
{

using WrxCallback = void (*)(void *context);

enum class WrxRxMode : uint8_t
{
    AnyPacket = 0,
    AddressedPacket = 1,
    AssociatedGateway = 2,
};

/** RectifierFirst is the passive path (GPIO14 low). LnaFirst drives GPIO14 high. */
enum class WrxRfPath : uint8_t
{
    RectifierFirst = 0,
    LnaFirst = 1,
};

class WrxRadio
{
public:
    WrxRadio();
    ~WrxRadio();

    WrxRadio(const WrxRadio &) = delete;
    WrxRadio &operator=(const WrxRadio &) = delete;

    void init();
    void set_short_addr(uint16_t addr);
    uint16_t short_addr() const;

    void set_callback(WrxCallback cb, void *context);
    void enable_rx(WrxRxMode mode);
    void reenable();

    /** Key ID from the last received wakeup frame. */
    uint8_t key_id() const;

    /** RSSI estimate (dBm-ish) from last wakeup; -100 if unavailable. */
    int8_t rssi() const;

    /** Sequence number from the last saved wakeup frame. */
    uint8_t seq_num() const;

    /** Frame counter from the last saved wakeup frame. */
    uint32_t frame_counter() const;

    /**
     * Front-end path. RectifierFirst restores the rectifier profile and clears
     * GPIO14 (RF_SW1, passive). LnaFirst programs the LNA char table (gain 7,
     * bias generator tied on, ADC ring on) and drives GPIO14 high. Park leaves
     * GPIO14 alone, so a later park_gpios_for_sleep() does not undo the switch.
     */
    void set_rf_path(WrxRfPath path);

    /** Save the frame from ISR context (called by the private ISR shim). */
    void save_frame_from_isr();

private:
    struct Impl;
    Impl *impl_;
};

/**
 * Cooperative foreground event loop used by wakeup / Evernet examples.
 * Blocks forever, dispatching queued chip callbacks (including WRX).
 */
void run_event_loop();

} // namespace ea3000

#endif
