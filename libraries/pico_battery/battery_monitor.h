/* SPDX-License-Identifier: MPL-2.0

Copyright (c) 2026 Adrian Cruceru - https://github.com/AdrianCX/picohive-firmware

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.
*/

#pragma once

#include <stdint.h>

#include "pico_mjson.h"

enum class BatteryChem : uint8_t { LiIon, LiFePO4, NiMH };

enum class BatteryState : uint8_t { Off, NoReading, Ok, Low, Critical };

struct BatterySettings
{
    int pin = -1;
    float ratio = 1.0f;
    float cal = 1.0f;
    uint8_t cells = 1;
    BatteryChem chem = BatteryChem::LiIon;
    uint8_t low = 20;
};

class BatteryMonitor
{
public:
    static BatteryMonitor& get();

    void set_defaults(const BatterySettings& settings);
    void load_config(const JsonView& config);
    void update(uint64_t now_us);

    BatteryState state() const { return m_state; }
    const BatterySettings& settings() const { return m_settings; }
    float volts() const { return m_volts; }
    float pin_volts() const { return m_pin_volts; }
    int percent() const { return m_percent; }

    static const char *state_name(BatteryState state);
    static const char *chem_name(BatteryChem chem);

    void describe(char *out, uint32_t len) const;

private:
    void apply();
    void sample(uint64_t now_us);

    BatterySettings m_defaults;
    BatterySettings m_settings;
    bool m_loaded = false;
    uint32_t m_config_hash = 0;

    BatteryState m_state = BatteryState::Off;
    bool m_have = false;
    float m_pin_volts = 0.0f;
    float m_volts = 0.0f;
    int m_percent = -1;
    uint64_t m_next_us = 0;
    uint64_t m_logged_us = 0;
};
