#include <psxapi.h>
#include <psxpad.h>

#include "input.h"

static uint8_t pad_buffer[2][34];
static uint16_t previous_buttons;

void input_init(void) {
	EnterCriticalSection();
	InitPAD(
		pad_buffer[0], sizeof(pad_buffer[0]),
		pad_buffer[1], sizeof(pad_buffer[1])
	);
	StartPAD();
	ChangeClearPAD(0);
	ExitCriticalSection();
}

void input_read(uint16_t *held_buttons, uint16_t *pressed_buttons, InputHistory *history) {
	PADTYPE *pad = (PADTYPE *) pad_buffer[0];
	uint16_t buttons = 0;

	if (
		(pad->stat == 0) &&
		((pad->type == PAD_ID_DIGITAL) ||
		 (pad->type == PAD_ID_ANALOG_STICK) ||
		 (pad->type == PAD_ID_ANALOG))
	) {
		buttons = (uint16_t) ~pad->btn;
	}

	*held_buttons = buttons;
	*pressed_buttons = buttons & (uint16_t) ~previous_buttons;
	previous_buttons = buttons;

	for (uint8_t i = 0; i < INPUT_HISTORY_LENGTH; i++) {
		if (history->age_frames[i] < UINT8_MAX)
			history->age_frames[i]++;
	}

	if (*pressed_buttons != 0) {
		for (uint8_t i = INPUT_HISTORY_LENGTH - 1; i > 0; i--) {
			history->buttons[i] = history->buttons[i - 1];
			history->age_frames[i] = history->age_frames[i - 1];
		}
		history->buttons[0] = *pressed_buttons;
		history->age_frames[0] = 0;
	}
}

void input_history_clear(InputHistory *history) {
	for (uint8_t i = 0; i < INPUT_HISTORY_LENGTH; i++) {
		history->buttons[i] = 0;
		history->age_frames[i] = 0;
	}
}

uint8_t input_history_matches(
	const InputHistory *history,
	const uint16_t *command,
	uint8_t command_length,
	uint8_t max_age_frames)
{
	if (command_length == 0 || command_length > INPUT_HISTORY_LENGTH)
		return 0;

	if (history->age_frames[command_length - 1] > max_age_frames)
		return 0;

	for (uint8_t i = 0; i < command_length; i++) {
		uint16_t expected = command[command_length - i - 1];
		if ((history->buttons[i] & expected) != expected)
			return 0;
	}

	return 1;
}