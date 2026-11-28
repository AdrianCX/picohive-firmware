/* SPDX-License-Identifier: MPL-2.0

Copyright (c) 2026 Adrian Cruceru - https://github.com/AdrianCX/picohive-firmware

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.
*/

#pragma once

#include <stdint.h>

#include "pico_mjson.h"
#include "pwm_motor.h"

class SharedBuffer;

#ifndef MOTORS_MAX
#define MOTORS_MAX 8
#endif

#ifndef MOTORS_MAX_SLEEP_PINS
#define MOTORS_MAX_SLEEP_PINS 4
#endif

#ifndef MOTORS_MAX_RUN_MS
#define MOTORS_MAX_RUN_MS 10000
#endif

// What a motor does when the vehicle is driven as a whole.
enum class MotorRole : uint8_t
{
    None,    // only moved by motor/<n>
    Left,    // tank / skid steer, left side
    Right,   // right side
    Drive,   // forward and back only (the drive motor of a car)
    Steer,   // left and right only (a DC steering motor, + is right)
};

// Every motor of the board, set up from the "motors" settings:
//
//   "motors": {
//     "freq": 1000, "min": 0, "max": 100,          PWM Hz, % duty at power 1 and 100
//     "decay": "fast" | "slow", "stop": "coast" | "brake",
//     "timeout": 1500,                             ms without a command before all stop, 0 never
//     "sleep_idle": false,                         sleep pins low while their motors are all stopped
//     "list": [
//       { "name": "left front", "a": 17, "b": 16, "mode": "inin" | "phen",
//         "sleep": 20, "role": "left" | "right" | "drive" | "steer" | "none", "rev": false }
//     ]
//   }
//
// Sleep pins (nSLEEP / EN of the driver chip) may be shared: one DRV8833 has two
// motors behind one pin. A sleep pin is high (awake) while any of its motors may run.
//
// Call load_config() from on_config_update() and update() from on_update().
class MotorManager
{
public:
    static MotorManager& get();

    void load_config(const JsonView& config);
    void update(uint64_t now_us);

    // -100..100 each: forward (+) / back, and turn right (+) / left. ms 0 runs until the timeout.
    void drive(uint64_t now_us, int forward, int turn, uint32_t ms = 0);

    // Left and right side directly, the way a tank is driven.
    void tank(uint64_t now_us, int left, int right, uint32_t ms = 0);

    // One motor, by its place in the settings' list, from 1. False when there is no such motor (or it was rejected).
    bool run_motor(uint64_t now_us, unsigned int number, int power, uint32_t ms = 0);

    void stop();

    unsigned int count() const { return m_count; }
    bool moving() const;

    // One line per motor and per problem with the settings, for the motors command.
    void describe(SharedBuffer& out) const;

private:
    MotorManager() = default;

    struct Entry
    {
        PwmMotor motor;
        MotorPins pins;
        MotorRole role = MotorRole::None;
        int8_t sleep = -1;
        uint8_t number = 0;
        char name[24] = {};
    };

    void release();
    bool load_motor(const JsonView& config, unsigned int index, Entry& entry);
    bool pin_ok(int pin, const char *what, unsigned int index);
    bool claim(int pin, const char *what, unsigned int index);
    int sleep_slot(int pin);
    void problem(const char *format, ...) __attribute__((format(printf, 2, 3)));
    void apply(uint64_t now_us, uint32_t ms);
    void wake_sleep_pins();

    Entry m_motors[MOTORS_MAX];
    unsigned int m_count = 0;

    int8_t m_sleep_pins[MOTORS_MAX_SLEEP_PINS] = {};
    unsigned int m_sleep_count = 0;
    bool m_sleep_awake[MOTORS_MAX_SLEEP_PINS] = {};

    MotorTiming m_timing;
    uint32_t m_timeout_ms = 1500;
    bool m_sleep_idle = false;

    uint64_t m_used_pins = 0;
    uint64_t m_last_command_us = 0;
    uint64_t m_stop_at_us = 0;

    char m_problems[192] = {};
    uint32_t m_config_hash = 0;
    bool m_loaded = false;
};
