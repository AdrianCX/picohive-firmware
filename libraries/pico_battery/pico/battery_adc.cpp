/* SPDX-License-Identifier: MPL-2.0

Copyright (c) 2026 Adrian Cruceru - https://github.com/AdrianCX/picohive-firmware

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.
*/

#include "hardware/adc.h"

#include "battery_adc.h"

namespace
{
    constexpr float ADC_VREF = 3.3f;
    constexpr int SAMPLES = 16;
    bool s_adc_ready = false;
}

bool battery_adc_setup(int gpio)
{
    if ((gpio < 26) || (gpio > 28))
    {
        return false;
    }
    if (!s_adc_ready)
    {
        adc_init();
        s_adc_ready = true;
    }
    adc_gpio_init(gpio);
    return true;
}

float battery_adc_volts(int gpio)
{
    if (!s_adc_ready || (gpio < 26) || (gpio > 28))
    {
        return -1.0f;
    }
    adc_select_input((unsigned)(gpio - 26));
    uint32_t sum = 0;
    for (int i = 0; i < SAMPLES; ++i)
    {
        sum += adc_read();
    }
    return (float)sum / SAMPLES * ADC_VREF / 4096.0f;
}
