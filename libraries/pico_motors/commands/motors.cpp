/* SPDX-License-Identifier: MPL-2.0

Copyright (c) 2026 Adrian Cruceru - https://github.com/AdrianCX/picohive-firmware

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.
*/

#include "motor_manager.h"
#include "motors.h"
#include "reply_buffer.h"

bool MotorsStatus::on_header(CommandContext& ctx)
{
    if (ctx.args == "stop")
    {
        MotorManager::get().stop();
    }
    else if (!ctx.args.empty())
    {
        return ctx.reply("expected motors or motors/stop");
    }

    ReplyBuffer text(ctx, 1024);

    if (!text)
    {
        return ctx.reply("no memory for the reply");
    }

    MotorManager::get().describe(text);
    return ctx.reply(text);
}

MQTT_COMMAND(MotorsStatus);
WS_COMMAND(MotorsStatus);
AI_COMMAND(MotorsStatus);
