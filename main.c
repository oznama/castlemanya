#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include "ui/menu.h"
#include "ui/splash_screen.h"

#include "ui/game_over.h"
#include "ui/gameplay.h"
#include "gameplay/many.h"
#include "engine/audio.h"
#include "engine/cd_loader.h"
#include "engine/game_settings.h"
#include "graphics/graphic.h"
#include "helpers/level/level_manager.h"

/* Nivel y sala iniciales de una partida nueva */
#define START_LEVEL 1
#define START_ROOM 1

/* CONTINUE: conserva nivel, experiencia, atributos y reliquias, pero
 * restablece el estado transitorio y recarga HP/MP al maximo. */
static void continue_progress(uint8_t *currentLevel, uint8_t *currentRoom)
{
	MANY_OBJECT *many_ptr = many_get_instance();
	*currentLevel = game_settings_get_start_level();
    *currentRoom = game_settings_get_start_room();
	many_reset_spawn();
	many_ptr->hp = many_ptr->max_hp;
	many_ptr->mp = many_ptr->max_mp;
}

/* Nueva partida: reinicia el progreso y comienza en el nivel y sala iniciales. */
static void reset_progress(uint8_t *currentLevel, uint8_t *currentRoom)
{
    LevelProgress progress = {0};
    *currentLevel = game_settings_get_start_level();
    *currentRoom = game_settings_get_start_room();

    many_reset_new_game();
    level_manager_set_progress_state(&progress);
}

int main()
{
    game_settings_reset();

	/* Mostrar el logotipo de la compania solo al iniciar el juego. */
	splash_screen_display();

	int dummy;
	// Usa la dirección de memoria en el stack como semilla
	srand((unsigned int)(uintptr_t)&dummy);

	uint8_t currentLevel = START_LEVEL, currentRoom = START_ROOM;
	GameState currentState;

	/* Respaldo para CONTINUE al arrancar sin una partida previa cargada. */
	many_reset_new_game();

	/* Inicializacion unica del audio (SPU + carga del VAG del latigo). */
	// if (audio_init() != AUDIO_OK)
	// {
	// 	printf("Error inicializando el sistema de audio\n");
	// }

	/* Bucle de estados: menú -> juego -> (game over) -> menú ... */
	for (;;)
	{
		currentState = menu_display();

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

		currentState = gameplay_main(&currentLevel, &currentRoom);
		if (currentState == GAME_STATE_GAMEOVER)
			game_over_display();

		/* Asegurar que la musica no continue al volver al menu. */
		audio_stop_music();
	}

	return 0;
}
