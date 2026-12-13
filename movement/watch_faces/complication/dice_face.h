#ifndef DICE_FACE_H_
#define DICE_FACE_H_

/*
 * DICE face
 *
 * A polyhedral dice roller for tabletop games.
 * Supports d4, d6, d8, d10, d12, d20 and d100.
 *
 * LIGHT cycles the die type (shown at left; "C" = d100).
 * ALARM rolls the die.
 * SHAKE the watch to roll too (uses the accelerometer board).
 * LONG-press ALARM toggles shake-to-roll on/off (SIGNAL indicator shows it is on).
 *
 * Without the accelerometer board, shake-to-roll simply never triggers.
 */

#include "movement.h"

typedef struct {
    uint8_t die_index;
    uint8_t rolled_value;
    uint8_t animation_frame;
    bool is_rolling;
    bool shake_enabled;
} dice_state_t;

void dice_face_setup(movement_settings_t *settings, uint8_t watch_face_index, void ** context_ptr);
void dice_face_activate(movement_settings_t *settings, void *context);
bool dice_face_loop(movement_event_t event, movement_settings_t *settings, void *context);
void dice_face_resign(movement_settings_t *settings, void *context);

#define dice_face ((const watch_face_t){ \
    dice_face_setup, \
    dice_face_activate, \
    dice_face_loop, \
    dice_face_resign, \
    NULL, \
})

#endif // DICE_FACE_H_
