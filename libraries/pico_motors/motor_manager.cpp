/* SPDX-License-Identifier: MPL-2.0

Copyright (c) 2026 Adrian Cruceru - https://github.com/AdrianCX/picohive-firmware

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.
*/

#include <stdarg.h>
#include <stdio.h>

#include "os_platform.h"

#include "motor_manager.h"
#include "pico_logger.h"
#include "shared_buffer.h"

#ifdef NUM_BANK0_GPIOS
static const int GPIO_COUNT = NUM_BANK0_GPIOS;
#else
static const int GPIO_COUNT = 30;
#endif

static_assert(GPIO_COUNT <= 64, "m_used_pins holds a bit per gpio");

static bool wifi_pin(int pin)
{
    return (pin == 23) || (pin == 24) || (pin == 25) || (pin == 29);
}

static int clamp100(int value)
{
    return (value > 100) ? 100 : ((value < -100) ? -100 : value);
}

static uint32_t fnv1a(const char *data, uint32_t len)
{
    uint32_t hash = 2166136261u;

    for (uint32_t i = 0; i < len; ++i)
    {
        hash = (hash ^ (uint8_t)data[i]) * 16777619u;
    }

    return hash;
}

static const char *role_name(MotorRole role)
{
    switch (role)
    {
        case MotorRole::Left: return "left";
        case MotorRole::Right: return "right";
        case MotorRole::Drive: return "drive";
        case MotorRole::Steer: return "steer";
        default: return "none";
    }
}

MotorManager& MotorManager::get()
{
    static MotorManager instance;
    return instance;
}

void MotorManager::problem(const char *format, ...)
{
    size_t start = strlen(m_problems);

    if (start + 2 >= sizeof(m_problems))
    {
        return;
    }

    va_list ap;
    va_start(ap, format);
    vsnprintf(m_problems + start, sizeof(m_problems) - start - 1, format, ap);
    va_end(ap);

    trace("MotorManager: %s", m_problems + start);
    strcat(m_problems, "\n");
}

bool MotorManager::pin_ok(int pin, const char *what, unsigned int index)
{
    if ((pin < 0) || (pin >= GPIO_COUNT))
    {
        problem("motor %u: %s pin %d is not a gpio, 0..%d", index + 1, what, pin, GPIO_COUNT - 1);
        return false;
    }

    if (wifi_pin(pin))
    {
        problem("motor %u: %s pin %d belongs to the wifi chip", index + 1, what, pin);
        return false;
    }

    return true;
}

bool MotorManager::claim(int pin, const char *what, unsigned int index)
{
    if (!pin_ok(pin, what, index))
    {
        return false;
    }

    if (m_used_pins & (1ull << pin))
    {
        problem("motor %u: %s pin %d is already in use", index + 1, what, pin);
        return false;
    }

    m_used_pins |= (1ull << pin);
    return true;
}

int MotorManager::sleep_slot(int pin)
{
    for (unsigned int i = 0; i < m_sleep_count; ++i)
    {
        if (m_sleep_pins[i] == pin)
        {
            return (int)i;
        }
    }

    if (m_sleep_count >= MOTORS_MAX_SLEEP_PINS)
    {
        return -1;
    }

    m_sleep_pins[m_sleep_count] = (int8_t)pin;
    return (int)m_sleep_count++;
}

void MotorManager::release()
{
    for (unsigned int i = 0; i < m_count; ++i)
    {
        m_motors[i].motor.detach();
    }

    for (unsigned int i = 0; i < m_sleep_count; ++i)
    {
        gpio_put(m_sleep_pins[i], 0);
        gpio_init(m_sleep_pins[i]);
    }

    m_count = 0;
    m_sleep_count = 0;
    m_used_pins = 0;
    m_stop_at_us = 0;
}

bool MotorManager::load_motor(const JsonView& config, unsigned int index, Entry& entry)
{
    char path[48];
    int64_t a = -1;
    int64_t b = -1;
    int64_t sleep = -1;

    snprintf(path, sizeof(path), "$.motors.list[%u].a", index);
    config.get_int(path, a);
    snprintf(path, sizeof(path), "$.motors.list[%u].b", index);
    config.get_int(path, b);
    snprintf(path, sizeof(path), "$.motors.list[%u].sleep", index);
    config.get_int(path, sleep);

    snprintf(entry.name, sizeof(entry.name), "motor %u", index + 1);
    snprintf(path, sizeof(path), "$.motors.list[%u].name", index);
    config.get_string(path, entry.name, sizeof(entry.name));

    entry.pins = MotorPins();
    snprintf(path, sizeof(path), "$.motors.list[%u].mode", index);
    entry.pins.mode = config.same_string(path, "phen") ? MotorMode::PhEn : MotorMode::InIn;
    snprintf(path, sizeof(path), "$.motors.list[%u].rev", index);
    config.get_bool(path, entry.pins.reverse);

    entry.role = MotorRole::None;
    snprintf(path, sizeof(path), "$.motors.list[%u].role", index);
    if (config.same_string(path, "left")) entry.role = MotorRole::Left;
    else if (config.same_string(path, "right")) entry.role = MotorRole::Right;
    else if (config.same_string(path, "drive")) entry.role = MotorRole::Drive;
    else if (config.same_string(path, "steer")) entry.role = MotorRole::Steer;

    bool phen = (entry.pins.mode == MotorMode::PhEn);

    uint64_t before = m_used_pins;

    if (!claim((int)a, phen ? "PH" : "IN1", index) || !claim((int)b, phen ? "EN" : "IN2", index))
    {
        m_used_pins = before;
        return false;
    }

    entry.number = (uint8_t)(index + 1);
    entry.pins.a = (uint8_t)a;
    entry.pins.b = (uint8_t)b;
    entry.sleep = -1;

    if (sleep >= 0)
    {
        int slot = pin_ok((int)sleep, "sleep", index) ? sleep_slot((int)sleep) : -2;

        if (slot < 0)
        {
            if (slot == -1)
            {
                problem("motor %u: more than %d sleep pins", index + 1, MOTORS_MAX_SLEEP_PINS);
            }

            m_used_pins = before;
            return false;
        }

        entry.sleep = (int8_t)slot;
    }

    return true;
}

void MotorManager::load_config(const JsonView& config)
{
    JsonView motors = config.find("$.motors");
    uint32_t hash = fnv1a(motors.data() ? motors.data() : "", motors.length());

    if (m_loaded && (hash == m_config_hash))
    {
        return;
    }

    m_loaded = true;
    m_config_hash = hash;

    release();
    m_problems[0] = 0;

    m_timing = MotorTiming();
    m_timeout_ms = 1500;
    m_sleep_idle = false;

    uint32_t value = 0;

    if (config.get_uint("$.motors.freq", value))
    {
        m_timing.frequency_hz = (value < 10) ? 10 : ((value > 100000) ? 100000 : value);
    }

    if (config.get_uint("$.motors.min", value))
    {
        m_timing.min_duty = (uint8_t)((value > 100) ? 100 : value);
    }

    if (config.get_uint("$.motors.max", value))
    {
        m_timing.max_duty = (uint8_t)((value > 100) ? 100 : value);
    }

    if (m_timing.max_duty < m_timing.min_duty)
    {
        m_timing.max_duty = m_timing.min_duty;
    }

    m_timing.decay = config.same_string("$.motors.decay", "slow") ? MotorDecay::Slow : MotorDecay::Fast;
    m_timing.brake_on_stop = config.same_string("$.motors.stop", "brake");

    if (config.get_uint("$.motors.timeout", value))
    {
        m_timeout_ms = value;
    }

    config.get_bool("$.motors.sleep_idle", m_sleep_idle);

    unsigned int listed = 0;
    char path[32];

    for (; listed < 64; ++listed)
    {
        snprintf(path, sizeof(path), "$.motors.list[%u]", listed);

        if (config.type(path) != JsonType::Object)
        {
            break;
        }

        if (m_count >= MOTORS_MAX)
        {
            problem("motor %u: only %d motors fit, the rest are left out", listed + 1, MOTORS_MAX);
            break;
        }

        Entry& entry = m_motors[m_count];

        if (load_motor(config, listed, entry))
        {
            ++m_count;
        }
    }

    // Motors first: a sleep pin that is also a motor's pin is a wiring mistake.
    for (unsigned int i = 0; i < m_sleep_count; ++i)
    {
        int pin = m_sleep_pins[i];

        if (m_used_pins & (1ull << pin))
        {
            problem("sleep pin %d is also a motor pin, it is left alone", pin);
            m_sleep_pins[i] = -1;
            continue;
        }

        m_used_pins |= (1ull << pin);
        m_sleep_awake[i] = !m_sleep_idle;

        gpio_init(pin);
        gpio_set_drive_strength(pin, GPIO_DRIVE_STRENGTH_8MA);
        gpio_set_dir(pin, GPIO_OUT);
        gpio_put(pin, m_sleep_awake[i]);
    }

    for (unsigned int i = 0; i < m_count; ++i)
    {
        m_motors[i].motor.attach(m_motors[i].pins, &m_timing);
    }

    trace("MotorManager::load_config: %u motors, %u sleep pins, %u Hz, duty %u..%u%%, timeout %u ms",
          m_count, m_sleep_count, (unsigned int)m_timing.frequency_hz, m_timing.min_duty, m_timing.max_duty,
          (unsigned int)m_timeout_ms);
}

bool MotorManager::moving() const
{
    for (unsigned int i = 0; i < m_count; ++i)
    {
        if (m_motors[i].motor.power() != 0)
        {
            return true;
        }
    }

    return false;
}

void MotorManager::wake_sleep_pins()
{
    for (unsigned int s = 0; s < m_sleep_count; ++s)
    {
        if (m_sleep_pins[s] < 0)
        {
            continue;
        }

        bool awake = !m_sleep_idle;

        for (unsigned int i = 0; !awake && (i < m_count); ++i)
        {
            awake = (m_motors[i].sleep == (int8_t)s) && (m_motors[i].motor.power() != 0);
        }

        if (awake != m_sleep_awake[s])
        {
            m_sleep_awake[s] = awake;
            gpio_put(m_sleep_pins[s], awake);
        }
    }
}

void MotorManager::apply(uint64_t now_us, uint32_t ms)
{
    ms = (ms > MOTORS_MAX_RUN_MS) ? MOTORS_MAX_RUN_MS : ms;

    m_last_command_us = now_us;
    m_stop_at_us = (ms > 0) ? (now_us + ((uint64_t)ms * 1000)) : 0;
    wake_sleep_pins();
}

void MotorManager::drive(uint64_t now_us, int forward, int turn, uint32_t ms)
{
    forward = clamp100(forward);
    turn = clamp100(turn);

    for (unsigned int i = 0; i < m_count; ++i)
    {
        switch (m_motors[i].role)
        {
            case MotorRole::Left: m_motors[i].motor.set_power(clamp100(forward + turn)); break;
            case MotorRole::Right: m_motors[i].motor.set_power(clamp100(forward - turn)); break;
            case MotorRole::Drive: m_motors[i].motor.set_power(forward); break;
            case MotorRole::Steer: m_motors[i].motor.set_power(turn); break;
            default: break;
        }
    }

    apply(now_us, ms);
}

void MotorManager::tank(uint64_t now_us, int left, int right, uint32_t ms)
{
    left = clamp100(left);
    right = clamp100(right);

    for (unsigned int i = 0; i < m_count; ++i)
    {
        switch (m_motors[i].role)
        {
            case MotorRole::Left: m_motors[i].motor.set_power(left); break;
            case MotorRole::Right: m_motors[i].motor.set_power(right); break;
            case MotorRole::Drive: m_motors[i].motor.set_power((left + right) / 2); break;
            case MotorRole::Steer: m_motors[i].motor.set_power((left - right) / 2); break;
            default: break;
        }
    }

    apply(now_us, ms);
}

bool MotorManager::run_motor(uint64_t now_us, unsigned int number, int power, uint32_t ms)
{
    for (unsigned int i = 0; i < m_count; ++i)
    {
        if (m_motors[i].number == number)
        {
            m_motors[i].motor.set_power(power);
            apply(now_us, ms);
            return true;
        }
    }

    return false;
}

void MotorManager::stop()
{
    for (unsigned int i = 0; i < m_count; ++i)
    {
        m_motors[i].motor.set_power(0);
    }

    m_stop_at_us = 0;
    wake_sleep_pins();
}

void MotorManager::update(uint64_t now_us)
{
    if ((m_count == 0) || !moving())
    {
        return;
    }

    if (m_stop_at_us != 0)
    {
        if (now_us >= m_stop_at_us)
        {
            trace("MotorManager::update: timed run over, stopping");
            stop();
        }

        return;
    }

    if ((m_timeout_ms > 0) && ((now_us - m_last_command_us) > ((uint64_t)m_timeout_ms * 1000)))
    {
        trace("MotorManager::update: nothing for %u ms, stopping", (unsigned int)((now_us - m_last_command_us) / 1000));
        stop();
    }
}

void MotorManager::describe(SharedBuffer& out) const
{
    if (m_count == 0)
    {
        out.append_snprintf("no motors set up\n");
    }
    else
    {
        out.append_snprintf("%u Hz, duty %u..%u%%, %s decay, %s at stop, timeout %u ms\n",
                            (unsigned int)m_timing.frequency_hz, m_timing.min_duty, m_timing.max_duty,
                            (m_timing.decay == MotorDecay::Slow) ? "slow" : "fast",
                            m_timing.brake_on_stop ? "brake" : "coast", (unsigned int)m_timeout_ms);
    }

    for (unsigned int i = 0; i < m_count; ++i)
    {
        const Entry& entry = m_motors[i];
        bool phen = (entry.pins.mode == MotorMode::PhEn);

        out.append_snprintf("%u\t%s\t%s\t%s %u %s %u%s", entry.number, entry.name, role_name(entry.role),
                            phen ? "PH" : "IN1", entry.pins.a, phen ? "EN" : "IN2", entry.pins.b,
                            entry.pins.reverse ? " reversed" : "");

        if ((entry.sleep >= 0) && (m_sleep_pins[entry.sleep] >= 0))
        {
            out.append_snprintf(", sleep %d %s", m_sleep_pins[entry.sleep],
                                m_sleep_awake[entry.sleep] ? "awake" : "asleep");
        }

        out.append_snprintf("\t%d\n", entry.motor.power());
    }

    if (m_problems[0] != 0)
    {
        out.append_snprintf("%s", m_problems);
    }
}
