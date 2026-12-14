#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include "ui/menu.h"

#include "ui/gameplay.h"
#include "gameplay/many.h"
#include "graphics/graphic.h"
#include "helpers/level/level_manager.h"

/* Nivel y sala iniciales de una partida nueva */
#define START_LEVEL 1
#define START_ROOM 1

/* Completa el fade a negro iniciado por gameplay_main al morir Many.
 * Debe ejecutarse antes de menu_display() para que el menu reemplace un
 * frame completamente negro en lugar de la muerte de Many. */
static void complete_gameover_fade(void)
{
	for (uint8_t level = 1; level <= GRAPHIC_FADE_STEPS; level++)
	{
		graphic_fade_overlay(level);
		graphic_display();
	}

	graphic_fade_overlay(GRAPHIC_FADE_BLACK);
	graphic_display();
}

/* CONTINUE: conserva nivel, experiencia, atributos y reliquias, pero
 * restablece el estado transitorio y recarga HP/MP al maximo. */
static void continue_progress(uint8_t *currentLevel, uint8_t *currentRoom)
{
	MANY_OBJECT *many_ptr = many_get_instance();
	/* Como el progreso de niveles vive en datos constantes y no se guardo en
	 * disco, la ubicacion guardada en main es la de la ultima partida. */
	// *currentLevel = 2; // (void)currentLevel;
	// *currentRoom = START_ROOM;

	many_reset_spawn();
	many_ptr->hp = many_ptr->max_hp;
	many_ptr->mp = many_ptr->max_mp;
}

/* Nueva partida: reinicia el progreso y comienza en el nivel y sala iniciales. */
static void reset_progress(uint8_t *currentLevel, uint8_t *currentRoom)
{
    LevelProgress progress = {0};

    *currentLevel = START_LEVEL;
    *currentRoom = START_ROOM;

    many_reset_new_game();
    level_manager_set_progress_state(&progress);
}

int main()
{

	int dummy;
	// Usa la dirección de memoria en el stack como semilla
	srand((unsigned int)(uintptr_t)&dummy);

	uint8_t currentLevel = START_LEVEL, currentRoom = START_ROOM;
	GameState currentState;

	/* Respaldo para CONTINUE al arrancar sin una partida previa cargada. */
	many_reset_new_game();
	/* Bucle de estados: menú -> juego -> (game over) -> menú ... */
	for (;;)
	{
		currentState = menu_display();

		if (currentState == GAME_STATE_SETTINGS)
		{
			/* Sin implementar todavia: volver al menu */
			continue;
		}

		if (currentState == GAME_STATE_CONTINUE)
		{
			continue_progress(&currentLevel, &currentRoom);
			currentState = GAME_STATE_GAME;
		}
		else
		{
			reset_progress(&currentLevel, &currentRoom);
			currentState = GAME_STATE_GAME;
		}

		gameplay_main(&currentLevel, &currentRoom);

		/* Al morir Many, oscurecer por completo la pantalla antes del menú */
		complete_gameover_fade();
	}

	return 0;
}
