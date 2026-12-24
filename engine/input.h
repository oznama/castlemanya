#pragma once

#include <stdint.h>

#define INPUT_HISTORY_LENGTH 10

typedef struct
{
    /* Más reciente primero. */
    uint16_t buttons[INPUT_HISTORY_LENGTH];
    uint8_t age_frames[INPUT_HISTORY_LENGTH];
} InputHistory;

void input_init(void);
void input_read(
    uint16_t *held_buttons,
    uint16_t *pressed_buttons,
    InputHistory *history);
void input_history_clear(InputHistory *history);
/* El comando se declara en orden cronologico y debe terminar con su pulsacion. */
uint8_t input_history_matches(
    const InputHistory *history,
    const uint16_t *command,
    uint8_t command_length,
    uint8_t max_age_frames);