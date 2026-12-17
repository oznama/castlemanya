#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include "ui/menu.h"

#include "ui/gameplay.h"
#include "gameplay/many.h"
#include "engine/audio.h"
#include "engine/cd_loader.h"
#include "graphics/graphic.h"
#include "helpers/level/level_manager.h"

/* Nivel y sala iniciales de una partida nueva */
#define START_LEVEL 1
#define START_ROOM 1
#define GAME_OVER_DURATION_FRAMES 300 /* Aproximadamente 5 segundos a 60 Hz. */

static void game_over_display(void)
{
	CD_TEXTURE game_over_texture;
	int load_result = cd_load_image("\\ASSETS\\IMG\\GAMEOVER.TIM", &game_over_texture);

	if (load_result != 0)
	{
		printf("Error cargando pantalla de game over (codigo %d)\n", load_result);
		return;
	}

	if ((game_over_texture.mode & 3) != 2)
	{
		printf("Error: Game-over.tim debe usar color de 16 bits\n");
		return;
	}

	/* La imagen de 320 px cruza el limite de 256 px de una pagina de textura. */
	CD_TEXTURE game_over_right_texture = game_over_texture;
	game_over_right_texture.image_x += 256;

	for (uint16_t frame = 0; frame < GAME_OVER_DURATION_FRAMES; frame++)
	{
		render_sprt(game_over_texture, 0, 0, 256, 240, 0, 0, 128, 128, 128);
		render_sprt(game_over_right_texture, 256, 0, 64, 240, 0, 0, 128, 128, 128);
		graphic_display();
	}
}

/* CONTINUE: conserva nivel, experiencia, atributos y reliquias, pero
 * restablece el estado transitorio y recarga HP/MP al maximo. */
static void continue_progress(uint8_t *currentLevel, uint8_t *currentRoom)
{
	MANY_OBJECT *many_ptr = many_get_instance();
	*currentLevel = 2;
    *currentRoom = 5;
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

	/* Inicializacion unica del audio (SPU + carga del VAG del latigo). */
	// if (audio_init() != AUDIO_OK)
	// {
	// 	printf("Error inicializando el sistema de audio\n");
	// }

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

		currentState = gameplay_main(&currentLevel, &currentRoom);
		if (currentState == GAME_STATE_GAMEOVER)
			game_over_display();

		/* Asegurar que la musica no continue al volver al menu. */
		audio_stop_music();
	}

	return 0;
}
