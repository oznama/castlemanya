#include <stdint.h>
#include <stdio.h>

#include "game_over.h"

#include "../engine/audio.h"
#include "../engine/cd_loader.h"
#include "../graphics/graphic.h"

#define GAME_OVER_DURATION_FRAMES 600 /* Aproximadamente 10 segundos a 60 Hz. */
#define GAME_OVER_FADE_IN_FRAMES (GAME_OVER_DURATION_FRAMES / 6)  /* Entrada: negro -> imagen */
#define GAME_OVER_FADE_OUT_FRAMES (GAME_OVER_DURATION_FRAMES / 6) /* Salida: imagen -> negro */

void game_over_display(void)
{
	CD_TEXTURE game_over_texture;
	int load_result;

	/* El audio debe estar inicializado (idempotente) para reproducir la pista XA. */
	if (audio_init() != AUDIO_OK)
	{
		printf("Error inicializando el sistema de audio en game over\n");
	}

	load_result = cd_load_image("\\ASSETS\\IMG\\GAMEOVER.TIM", &game_over_texture);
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

	/* Pista 2 de MUSIC.XA: suena una vez y se detiene sola al terminar (sin loop). */
	audio_stop_music();
	if (audio_play_game_over_music() != AUDIO_OK)
	{
		printf("Error iniciando la musica de game over\n");
	}

	/* La imagen de 320 px cruza el limite de 256 px de una pagina de textura. */
	CD_TEXTURE game_over_right_texture = game_over_texture;
	game_over_right_texture.image_x += 256;

	for (uint16_t frame = 0; frame < GAME_OVER_DURATION_FRAMES; frame++)
	{
		uint8_t fade_level = 0;

		/* Transicion de entrada: el overlay negro se reduce hasta desaparecer */
		if (frame < GAME_OVER_FADE_IN_FRAMES)
		{
			fade_level = (uint8_t)(
				((GAME_OVER_FADE_IN_FRAMES - 1 - frame) * GRAPHIC_FADE_BLACK +
				 GAME_OVER_FADE_IN_FRAMES - 1) /
				GAME_OVER_FADE_IN_FRAMES);
		}
		/* Transicion de salida: el overlay negro crece hasta cubrir la pantalla */
		else if (frame >= GAME_OVER_DURATION_FRAMES - GAME_OVER_FADE_OUT_FRAMES)
		{
			uint16_t fade_frame = frame - (GAME_OVER_DURATION_FRAMES - GAME_OVER_FADE_OUT_FRAMES);

			fade_level = (uint8_t)(
				(fade_frame * GRAPHIC_FADE_BLACK + GAME_OVER_FADE_OUT_FRAMES - 1) /
				GAME_OVER_FADE_OUT_FRAMES);
		}

		/* Si la pista no se repite, asegurar que se detenga al agotarse. */
		audio_ensure_music();
		graphic_fade_overlay(fade_level);
		render_sprt(game_over_texture, 0, 0, 256, 240, 0, 0, 128, 128, 128);
		render_sprt(game_over_right_texture, 256, 0, 64, 240, 0, 0, 128, 128, 128);
		graphic_display();
	}

	/* Asegurar que no quede reproduccion al volver al menu. */
	audio_stop_music();
}
