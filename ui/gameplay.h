#pragma once

#include <stdint.h>

#include "../engine/game_state.h"

/* Ejecuta el bucle de gameplay desde el nivel/sala indicados.
 * Al terminar, escribe en *currentLevel_inout y *currentRoom_inout el nivel y
 * la sala finales (por valor los cambios se perdian) y devuelve
 * GAME_STATE_GAMEOVER si Many murio, o GAME_STATE_GAME en cualquier otro caso. */
GameState gameplay_main(uint8_t *currentLevel_inout, uint8_t *currentRoom_inout);
