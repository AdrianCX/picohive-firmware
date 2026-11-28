/* SPDX-License-Identifier: MPL-2.0

Copyright (c) 2026 Adrian Cruceru - https://github.com/AdrianCX/picohive-firmware

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.
*/

#pragma once

#include "command_registration.h"

struct MotorsDrive
{
    static constexpr std::string_view name = "drive";
    static constexpr std::string_view help = "drive/<forward>/<turn>[/<ms>] - -100..100 each, + is forward and right, ms else until timeout";
    static constexpr std::string_view ai_help = "drive/<forward>/<turn>/<ms> - -100..100, + forward/right";

    bool on_header(CommandContext& ctx);
};
