/* SPDX-License-Identifier: MPL-2.0

Copyright (c) 2026 Adrian Cruceru - https://github.com/AdrianCX/picohive-firmware

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.
*/

#include "battery.h"
#include "battery_monitor.h"

bool BatteryStatus::on_header(CommandContext& ctx)
{
    if (!ctx.args.empty())
    {
        return ctx.reply("expected battery");
    }

    char text[160];
    BatteryMonitor::get().describe(text, sizeof(text));
    return ctx.reply(text);
}

MQTT_COMMAND(BatteryStatus);
WS_COMMAND(BatteryStatus);
AI_COMMAND(BatteryStatus);
