/* SPDX-License-Identifier: MPL-2.0

Copyright (c) 2026 Adrian Cruceru - https://github.com/AdrianCX/picohive-firmware

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.
*/

#pragma once

#include <stdint.h>

// How the two pins of a motor reach its H-bridge.
enum class MotorMode : uint8_t
{
    InIn,   // IN1/IN2, both PWM: DRV8833, DRV8871, DRV8874/DRV8876 with PMODE high, L9110...
    PhEn,   // PH (direction, plain GPIO) and EN (PWM): DRV8874/DRV8876 with PMODE low
};

// What the driver does in the off part of each PWM period (IN/IN only).
enum class MotorDecay : uint8_t
{
    Fast,   // the other input low: coasts between pulses, the usual choice
    Slow,   // the other input high: brakes between pulses, speed follows duty more closely
};

// Shared by every motor: one PWM frequency for all slices, and how power maps to duty.
struct MotorTiming
{
    uint32_t frequency_hz = 1000;
    uint8_t min_duty = 0;          // % duty at power 1: where the motor starts to turn
    uint8_t max_duty = 100;        // % duty at power 100
    MotorDecay decay = MotorDecay::Fast;
    bool brake_on_stop = false;    // IN/IN at power 0: both inputs high (brake) or low (coast)
};

struct MotorPins
{
    uint8_t a = 0;                 // IN1 (forward), or PH
    uint8_t b = 0;                 // IN2 (back), or EN
    MotorMode mode = MotorMode::InIn;
    bool reverse = false;          // swaps forward and back, for a motor wired the other way round
};

// One DC motor on an H-bridge, driven by the RP2040/RP2350 PWM slices.
class PwmMotor
{
public:
    // Sets up the pins and leaves the motor stopped. timing must outlive the motor.
    void attach(const MotorPins& pins, const MotorTiming *timing);

    // Back to plain inputs, so the driver's own pull downs hold it off.
    void detach();

    // -100..100, 0 stops. Clamped.
    void set_power(int power);
    int power() const { return m_power; }

    bool attached() const { return m_timing != nullptr; }

    // The counter's top for a frequency, and the divider that goes with it.
    static uint16_t setup_slice(unsigned int slice, uint32_t frequency_hz);

private:
    void pwm_pin(uint8_t gpio);
    void level(uint8_t gpio, uint32_t value);

    MotorPins m_pins;
    const MotorTiming *m_timing = nullptr;
    uint32_t m_top = 0;
    int m_power = 0;
};
