/*
 * Copyright (c) 2026 Everactive, Inc. All rights reserved.
 */

#ifndef EA3000M_915_DK_RUNTIME_HPP
#define EA3000M_915_DK_RUNTIME_HPP

#if defined(__arm__) || defined(__ARM_ARCH)
#include "gen3.h"

extern "C" void *__isr_vectors_ram[];

namespace ea3000m_915_dk
{

/** Point VTOR at the RAM vector table (required for WRX / event-loop examples). */
inline void use_ram_vectors()
{
    SCB->VTOR = reinterpret_cast<uint32_t>(__isr_vectors_ram);
}

/** Power down unused SRAM banks for low idle current. Call after chip_init(). */
void minimize_sram_power();

/**
 * Park GPIOs for low power on the EA3000M-915-DK.
 * GPIO0–3, GPIO5, and GPIO15 driven low (GPIO15: pull-down, LED off).
 * GPIO4 and GPIO8–13 driven high (populated 10 MΩ pull-ups).
 * GPIO6 (button buffer), GPIO7 (bootstrap pull-up), and GPIO14 (RF_SW1) are left untouched.
 * GPIO15 remains an output so the LED can still be blinked afterward.
 */
void park_gpios_for_sleep();

} // namespace ea3000m_915_dk

#else

namespace ea3000m_915_dk
{

inline void use_ram_vectors() {}

inline void minimize_sram_power() {}

inline void park_gpios_for_sleep() {}

} // namespace ea3000m_915_dk

#endif

#endif
