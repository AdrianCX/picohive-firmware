/* SPDX-License-Identifier: MPL-2.0

Copyright (c) 2026 Adrian Cruceru - https://github.com/AdrianCX/picohive-firmware

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.
*/

#include "os_platform.h"

#include "pwm_motor.h"

static const uint32_t MAX_TOP = 65534;

uint16_t PwmMotor::setup_slice(unsigned int slice, uint32_t frequency_hz)
{
    uint32_t cycles = clock_get_hz(clk_sys) / ((frequency_hz > 0) ? frequency_hz : 1);
    uint32_t divider = (cycles + MAX_TOP) / (MAX_TOP + 1);

    divider = (divider < 1) ? 1 : ((divider > 255) ? 255 : divider);

    uint32_t top = (cycles / divider) - 1;
    top = (top > MAX_TOP) ? MAX_TOP : ((top < 1) ? 1 : top);

    pwm_set_phase_correct(slice, false);
    pwm_set_clkdiv(slice, (float)divider);
    pwm_set_wrap(slice, (uint16_t)top);
    pwm_set_enabled(slice, true);
    return (uint16_t)top;
}

void PwmMotor::pwm_pin(uint8_t gpio)
{
    gpio_init(gpio);
    gpio_set_dir(gpio, GPIO_OUT);
    gpio_put(gpio, 0);

    m_top = setup_slice(pwm_gpio_to_slice_num(gpio), m_timing->frequency_hz);
    pwm_set_gpio_level(gpio, 0);
    gpio_set_function(gpio, GPIO_FUNC_PWM);
}

void PwmMotor::attach(const MotorPins& pins, const MotorTiming *timing)
{
    m_pins = pins;
    m_timing = timing;
    m_power = 0;

    if (m_pins.mode == MotorMode::PhEn)
    {
        gpio_init(m_pins.a);
        gpio_set_dir(m_pins.a, GPIO_OUT);
        gpio_put(m_pins.a, 0);
    }
    else
    {
        pwm_pin(m_pins.a);
    }

    pwm_pin(m_pins.b);
    set_power(0);
}

void PwmMotor::detach()
{
    if (m_timing == nullptr)
    {
        return;
    }

    set_power(0);

    if (m_pins.mode == MotorMode::InIn)
    {
        pwm_set_gpio_level(m_pins.a, 0);
    }

    pwm_set_gpio_level(m_pins.b, 0);

    gpio_init(m_pins.a);
    gpio_init(m_pins.b);

    m_timing = nullptr;
    m_power = 0;
}

void PwmMotor::level(uint8_t gpio, uint32_t value)
{
    pwm_set_gpio_level(gpio, (uint16_t)((value > (m_top + 1)) ? (m_top + 1) : value));
}

void PwmMotor::set_power(int power)
{
    if (m_timing == nullptr)
    {
        return;
    }

    power = (power > 100) ? 100 : ((power < -100) ? -100 : power);
    m_power = power;

    if (m_pins.reverse)
    {
        power = -power;
    }

    uint32_t full = m_top + 1;
    uint32_t magnitude = (uint32_t)((power < 0) ? -power : power);
    uint32_t duty = 0;

    if (magnitude > 0)
    {
        uint32_t low = m_timing->min_duty;
        uint32_t high = (m_timing->max_duty > low) ? m_timing->max_duty : low;
        uint32_t percent = low + (((high - low) * magnitude) / 100);

        duty = (full * percent) / 100;
    }

    if (m_pins.mode == MotorMode::PhEn)
    {
        gpio_put(m_pins.a, power < 0);
        level(m_pins.b, duty);
        return;
    }

    uint8_t driven = (power >= 0) ? m_pins.a : m_pins.b;
    uint8_t other = (power >= 0) ? m_pins.b : m_pins.a;

    if (magnitude == 0)
    {
        uint32_t still = m_timing->brake_on_stop ? full : 0;
        level(m_pins.a, still);
        level(m_pins.b, still);
    }
    else if (m_timing->decay == MotorDecay::Slow)
    {
        level(driven, full);
        level(other, full - duty);
    }
    else
    {
        level(other, 0);
        level(driven, duty);
    }
}
