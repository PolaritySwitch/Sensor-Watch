/*
 * MIT License
 *
 * Copyright (c) 2026 Joe
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */

#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#if __EMSCRIPTEN__
#include <time.h>
#endif
#include "dice_face.h"
#include "watch.h"
#ifndef __EMSCRIPTEN__
#include "lis2dw.h"
#endif

#define DICE_ANIMATION_TICK_FREQUENCY 8
#define DICE_IDLE_TICK_FREQUENCY 4   // fast enough to notice a shake promptly
#define DICE_SHAKE_THRESHOLD 12      // 1/64 of full scale; at +-4g this is 0.75g above rest, a firm shake

static const uint8_t DICE_TYPES[] = {4, 6, 8, 10, 12, 20, 100};
#define NUM_DICE_TYPES (sizeof(DICE_TYPES) / sizeof(DICE_TYPES[0]))

static volatile bool _shake_detected = false;

void dice_face_shake_callback(void);
void dice_face_shake_callback(void) {
    _shake_detected = true;
}

static void _display(dice_state_t *state) {
    char buf[8];
    uint8_t sides = DICE_TYPES[state->die_index];
    if (state->shake_enabled) watch_set_indicator(WATCH_INDICATOR_SIGNAL);
    else watch_clear_indicator(WATCH_INDICATOR_SIGNAL);

    if (state->rolled_value == 0) {
        if (sides == 100) sprintf(buf, " C    ");
        else sprintf(buf, "%2d    ", sides);
    } else if (sides == 100) {
        sprintf(buf, " C %3d", state->rolled_value);
    } else {
        sprintf(buf, "%2d %3d", sides, state->rolled_value);
    }
    watch_display_string(buf, 4);
}

static void _start_roll(dice_state_t *state) {
    uint8_t sides = DICE_TYPES[state->die_index];
#if __EMSCRIPTEN__
    state->rolled_value = rand() % sides + 1;
#else
    state->rolled_value = arc4random_uniform(sides) + 1;
#endif
    state->is_rolling = true;
    state->animation_frame = 0;
    movement_request_tick_frequency(DICE_ANIMATION_TICK_FREQUENCY);
}

static void _animate(dice_state_t *state) {
    // Spin a segment around the right-hand digits for a few frames, then show the result.
    static const char frames[][4] = {"-  ", " - ", "  -", " - "};
    if (state->animation_frame < 8) {
        watch_display_string((char *)frames[state->animation_frame % 4], 7);
        state->animation_frame++;
    } else {
        state->is_rolling = false;
        movement_request_tick_frequency(DICE_IDLE_TICK_FREQUENCY);
        _display(state);
    }
}

static void _shake_start(void) {
#ifndef __EMSCRIPTEN__
    _shake_detected = false;
    watch_enable_i2c();
    if (lis2dw_begin()) {
        lis2dw_set_low_power_mode(LIS2DW_LP_MODE_2);
        lis2dw_set_low_noise_mode(true);
        lis2dw_set_range(LIS2DW_CTRL6_VAL_RANGE_4G);
        lis2dw_set_data_rate(LIS2DW_DATA_RATE_25_HZ);
        lis2dw_configure_wakeup_int1(DICE_SHAKE_THRESHOLD, false, true);
        watch_register_interrupt_callback(A4, dice_face_shake_callback, INTERRUPT_TRIGGER_RISING);
    }
#endif
}

static void _shake_stop(void) {
#ifndef __EMSCRIPTEN__
    watch_register_interrupt_callback(A4, NULL, INTERRUPT_TRIGGER_RISING);
    lis2dw_set_data_rate(LIS2DW_DATA_RATE_POWERDOWN);
    watch_disable_i2c();
#endif
}

void dice_face_setup(movement_settings_t *settings, uint8_t watch_face_index, void ** context_ptr) {
    (void) settings;
    (void) watch_face_index;
    if (*context_ptr == NULL) {
        *context_ptr = malloc(sizeof(dice_state_t));
        memset(*context_ptr, 0, sizeof(dice_state_t));
        ((dice_state_t *)*context_ptr)->die_index = 5; // d20 by default
        ((dice_state_t *)*context_ptr)->shake_enabled = true;
    }
#if __EMSCRIPTEN__
    srand(time(NULL));
#endif
}

void dice_face_activate(movement_settings_t *settings, void *context) {
    (void) settings;
    dice_state_t *state = (dice_state_t *)context;
    state->rolled_value = 0;
    state->is_rolling = false;
    if (state->shake_enabled) _shake_start();
    movement_request_tick_frequency(DICE_IDLE_TICK_FREQUENCY);
}

bool dice_face_loop(movement_event_t event, movement_settings_t *settings, void *context) {
    dice_state_t *state = (dice_state_t *)context;

    if (state->is_rolling && event.event_type != EVENT_TICK) return true;

    switch (event.event_type) {
        case EVENT_ACTIVATE:
            watch_display_string("DI", 0);
            _display(state);
            break;
        case EVENT_TICK:
            if (state->is_rolling) {
                _animate(state);
            } else if (_shake_detected) {
                _shake_detected = false;
                if (state->shake_enabled) _start_roll(state);
            }
            break;
        case EVENT_LIGHT_BUTTON_UP:
            state->die_index = (state->die_index + 1) % NUM_DICE_TYPES;
            state->rolled_value = 0;
            _display(state);
            break;
        case EVENT_LIGHT_BUTTON_DOWN:
            // swallow: don't turn on the LED, LIGHT is the die selector here
            break;
        case EVENT_ALARM_BUTTON_UP:
            _start_roll(state);
            break;
        case EVENT_ALARM_LONG_PRESS:
            state->shake_enabled = !state->shake_enabled;
            if (state->shake_enabled) _shake_start(); else _shake_stop();
            _display(state);
            break;
        case EVENT_LOW_ENERGY_UPDATE:
            watch_display_string("DI SLP ", 0);
            break;
        default:
            movement_default_loop_handler(event, settings);
            break;
    }
    return true;
}

void dice_face_resign(movement_settings_t *settings, void *context) {
    (void) settings;
    dice_state_t *state = (dice_state_t *)context;
    if (state->shake_enabled) _shake_stop();
    watch_clear_indicator(WATCH_INDICATOR_SIGNAL);
}
