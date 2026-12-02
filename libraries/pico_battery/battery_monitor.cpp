/* SPDX-License-Identifier: MPL-2.0

Copyright (c) 2026 Adrian Cruceru - https://github.com/AdrianCX/picohive-firmware

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.
*/

#include <stdio.h>
#include <string.h>

#include "battery_adc.h"
#include "battery_monitor.h"
#include "pico_logger.h"

namespace
{
    constexpr uint64_t SAMPLE_US = 100000;
    constexpr float SMOOTH = 0.05f;
    constexpr uint64_t LOG_US = 300000000;
    constexpr int CRITICAL = 5;

    struct Point { float volts; float percent; };

    constexpr Point LIION[] = {
        { 3.00f, 0 }, { 3.30f, 5 }, { 3.50f, 12 }, { 3.60f, 20 }, { 3.70f, 40 },
        { 3.80f, 58 }, { 3.90f, 72 }, { 4.00f, 85 }, { 4.10f, 94 }, { 4.20f, 100 },
    };
    constexpr Point LIFEPO4[] = {
        { 2.80f, 0 }, { 3.00f, 5 }, { 3.15f, 12 }, { 3.20f, 20 }, { 3.25f, 40 },
        { 3.30f, 70 }, { 3.35f, 90 }, { 3.40f, 97 }, { 3.60f, 100 },
    };
    constexpr Point NIMH[] = {
        { 1.00f, 0 }, { 1.10f, 5 }, { 1.15f, 15 }, { 1.20f, 40 }, { 1.25f, 70 },
        { 1.30f, 90 }, { 1.40f, 100 },
    };

    template <size_t N>
    float on_curve(const Point (&curve)[N], float cell)
    {
        if (cell <= curve[0].volts) return 0.0f;
        for (size_t i = 1; i < N; ++i)
        {
            if (cell <= curve[i].volts)
            {
                float t = (cell - curve[i - 1].volts) / (curve[i].volts - curve[i - 1].volts);
                return curve[i - 1].percent + t * (curve[i].percent - curve[i - 1].percent);
            }
        }
        return 100.0f;
    }

    uint32_t fnv1a(const char *data, uint32_t len)
    {
        uint32_t hash = 2166136261u;
        for (uint32_t i = 0; i < len; ++i)
        {
            hash = (hash ^ (uint8_t)data[i]) * 16777619u;
        }
        return hash;
    }
}

BatteryMonitor& BatteryMonitor::get()
{
    static BatteryMonitor instance;
    return instance;
}

const char *BatteryMonitor::state_name(BatteryState state)
{
    switch (state)
    {
        case BatteryState::Off: return "off";
        case BatteryState::NoReading: return "no-reading";
        case BatteryState::Ok: return "ok";
        case BatteryState::Low: return "low";
        case BatteryState::Critical: return "critical";
    }
    return "?";
}

const char *BatteryMonitor::chem_name(BatteryChem chem)
{
    switch (chem)
    {
        case BatteryChem::LiIon: return "liion";
        case BatteryChem::LiFePO4: return "lifepo4";
        case BatteryChem::NiMH: return "nimh";
    }
    return "?";
}

void BatteryMonitor::set_defaults(const BatterySettings& settings)
{
    m_defaults = settings;
    if (!m_loaded)
    {
        m_settings = settings;
        apply();
    }
}

void BatteryMonitor::load_config(const JsonView& config)
{
    JsonView battery = config.find("$.battery");
    uint32_t hash = fnv1a(battery.data() ? battery.data() : "", battery.length());
    if (m_loaded && (hash == m_config_hash))
    {
        return;
    }
    m_loaded = true;
    m_config_hash = hash;

    BatterySettings s = m_defaults;
    int64_t pin = 0;
    double number = 0;
    uint32_t value = 0;
    char chem[16] = {};

    if (config.get_int("$.battery.pin", pin))
    {
        s.pin = (int)pin;
    }
    if (config.get_number("$.battery.ratio", number) && (number >= 1.0) && (number <= 100.0))
    {
        s.ratio = (float)number;
    }
    if (config.get_number("$.battery.cal", number) && (number >= 0.5) && (number <= 1.5))
    {
        s.cal = (float)number;
    }
    if (config.get_uint("$.battery.cells", value) && (value >= 1) && (value <= 24))
    {
        s.cells = (uint8_t)value;
    }
    if (config.get_uint("$.battery.low", value) && (value <= 90))
    {
        s.low = (uint8_t)value;
    }
    if (config.get_string("$.battery.chem", chem, sizeof(chem)))
    {
        if (strcmp(chem, "lifepo4") == 0) s.chem = BatteryChem::LiFePO4;
        else if (strcmp(chem, "nimh") == 0) s.chem = BatteryChem::NiMH;
        else if (strcmp(chem, "liion") == 0) s.chem = BatteryChem::LiIon;
    }

    m_settings = s;
    apply();
}

void BatteryMonitor::apply()
{
    m_have = false;
    m_percent = -1;
    m_next_us = 0;

    if (m_settings.pin < 0)
    {
        m_state = BatteryState::Off;
        trace("BatteryMonitor: off (no pin)");
        return;
    }
    if (!battery_adc_setup(m_settings.pin))
    {
        m_state = BatteryState::Off;
        trace("BatteryMonitor: gpio %d is not an ADC pin (26..28), off", m_settings.pin);
        return;
    }

    m_state = BatteryState::NoReading;
    trace("BatteryMonitor: gpio %d, ratio %.4f, cal %.4f, %uS %s, low at %u%%", m_settings.pin, (double)m_settings.ratio,
          (double)m_settings.cal, m_settings.cells, chem_name(m_settings.chem), m_settings.low);
}

void BatteryMonitor::update(uint64_t now_us)
{
    if ((m_state == BatteryState::Off) || (now_us < m_next_us))
    {
        return;
    }
    m_next_us = now_us + SAMPLE_US;
    sample(now_us);
}

void BatteryMonitor::sample(uint64_t now_us)
{
    float pin = battery_adc_volts(m_settings.pin);
    if (pin < 0.0f)
    {
        m_state = BatteryState::NoReading;
        return;
    }

    m_pin_volts = m_have ? (m_pin_volts + SMOOTH * (pin - m_pin_volts)) : pin;
    m_have = true;
    m_volts = m_pin_volts * m_settings.ratio * m_settings.cal;

    float cell = m_volts / (float)m_settings.cells;
    float percent = (m_settings.chem == BatteryChem::LiFePO4) ? on_curve(LIFEPO4, cell)
                  : (m_settings.chem == BatteryChem::NiMH) ? on_curve(NIMH, cell)
                  : on_curve(LIION, cell);
    m_percent = (int)(percent + 0.5f);

    BatteryState state = (m_percent <= CRITICAL) ? BatteryState::Critical
                       : (m_percent <= m_settings.low) ? BatteryState::Low
                       : BatteryState::Ok;

    if ((state != m_state) || (now_us - m_logged_us > LOG_US))
    {
        if (state != m_state)
        {
            trace("BatteryMonitor: %s -> %s, %.2f V (%d%%, %.3f V/cell)", state_name(m_state), state_name(state),
                  (double)m_volts, m_percent, (double)cell);
        }
        else
        {
            trace("BatteryMonitor: %.2f V, %d%%, %s", (double)m_volts, m_percent, state_name(state));
        }
        m_logged_us = now_us;
        m_state = state;
    }
}

void BatteryMonitor::describe(char *out, uint32_t len) const
{
    if (m_state == BatteryState::Off)
    {
        snprintf(out, len, "battery off (no ADC pin set: battery.pin 26..28)");
        return;
    }
    if (!m_have)
    {
        snprintf(out, len, "battery no-reading, gpio %d", m_settings.pin);
        return;
    }
    snprintf(out, len, "%.2f V %d%% %s, %uS %s, %.3f V/cell, pin %.3f V, ratio %.4f, cal %.4f, gpio %d",
             (double)m_volts, m_percent, state_name(m_state), m_settings.cells, chem_name(m_settings.chem),
             (double)(m_volts / (float)m_settings.cells), (double)m_pin_volts, (double)m_settings.ratio,
             (double)m_settings.cal, m_settings.pin);
}
