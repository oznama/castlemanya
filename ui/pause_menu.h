#pragma once

#include <stdint.h>
#include "../engine/game_state.h"
#include "../gameplay/many.h"

/* Muestra el menú de pausa con la información del jugador Many estilo Symphony of the Night.
 * Retorna cuando el usuario presiona START para volver al juego. */
void pause_menu_display(MANY_OBJECT *many_ptr);
