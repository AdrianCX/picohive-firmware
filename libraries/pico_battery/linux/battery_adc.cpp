/* SPDX-License-Identifier: MPL-2.0

Copyright (c) 2026 Adrian Cruceru - https://github.com/AdrianCX/picohive-firmware

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.
*/

#include <stdlib.h>

#include "battery_adc.h"

bool battery_adc_setup(int gpio)
{
    return (gpio >= 26) && (gpio <= 28);
}

float battery_adc_volts(int gpio)
{
    (void)gpio;
    const char *sim = getenv("BATTERY_SIM_PIN_VOLTS");
    return sim ? (float)atof(sim) : -1.0f;
}
