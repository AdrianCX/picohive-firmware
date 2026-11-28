/* SPDX-License-Identifier: MPL-2.0

Copyright (c) 2026 Adrian Cruceru - https://github.com/AdrianCX/picohive-firmware

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.
*/

#include "os_platform.h"

#include "motor.h"
#include "motor_args.h"
#include "motor_manager.h"

bool MotorsOne::on_header(CommandContext& ctx)
{
    int32_t v[3] = { 0, 0, 0 };
    int count = motor_args(ctx.args, v, 3);

    if ((count < 2) || (v[2] < 0))
    {
        return ctx.reply("expected motor/<n>/<power>[/<ms>], power -100..100");
    }

    if ((v[0] < 1) || !MotorManager::get().run_motor(to_us_since_boot(get_absolute_time()), (unsigned int)v[0],
                                                     (int)v[1], (uint32_t)v[2]))
    {
        return ctx.reply_fmt(80, "no motor %d set up, see motors", (int)v[0]);
    }

    return (count < 3) || ctx.reply_fmt(64, "motor %d at %d for %d ms", (int)v[0], (int)v[1], (int)v[2]);
}

MQTT_COMMAND(MotorsOne);
WS_COMMAND(MotorsOne);
