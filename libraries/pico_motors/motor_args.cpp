/* SPDX-License-Identifier: MPL-2.0

Copyright (c) 2026 Adrian Cruceru - https://github.com/AdrianCX/picohive-firmware

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.
*/

#include "motor_args.h"
#include "pico_helper.h"

int motor_args(std::string_view args, int32_t *out, int max)
{
    int count = 0;

    while (!args.empty())
    {
        size_t slash = args.find('/');
        std::string_view part = args.substr(0, slash);

        if ((count >= max) || !PicoHelper::parse_signed(part, out[count]))
        {
            return -1;
        }

        ++count;
        args = (slash == std::string_view::npos) ? std::string_view() : args.substr(slash + 1);
    }

    return count;
}
