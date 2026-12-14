/*
 * Copyright (c) 2026 Everactive, Inc. All rights reserved.
 */

#include <stdint.h>

struct sdk_code_desc_data
{
    char component_str[16];
    char rev_str[16];
    char git_str[16];
    uint32_t crc32_offset;
    char supported_pn[48];
    uint32_t feature_set;
};

__attribute__((section(".code_desc")))
const volatile sdk_code_desc_data code_desc_data = {
    "ea3000-sdk",
    "0.1.0-dev",
    "sdk",
    0,
    "830-00050",
    0,
};
