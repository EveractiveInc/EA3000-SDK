/*
 * Copyright (c) 2026 Everactive, Inc. All rights reserved.
 */

/**
 * EA3000M-915-DK low-power board helpers — thin wrappers over the ea3000 chip façade.
 */
#include "board/ea3000m_915_dk_runtime.hpp"
#include "chip/ea3000_chip.hpp"

namespace ea3000m_915_dk
{

void minimize_sram_power()
{
    ea3000::minimize_sram_power();
}

void park_gpios_for_sleep()
{
    ea3000::park_gpios_for_sleep();
}

} // namespace ea3000m_915_dk
