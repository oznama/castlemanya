#include <stdint.h>
#include <stdio.h>

#include "splash_screen.h"

#include "../engine/cd_loader.h"
#include "../graphics/graphic.h"

#define SPLASH_SCREEN_DURATION_SECONDS 2
#define PAL_FRAMES_PER_SECOND 50
#define NTSC_FRAMES_PER_SECOND 60

void splash_screen_display(void)
{
	CD_TEXTURE logo_texture;
	int load_result;

	graphic_init();

	const uint16_t duration_frames = (uint16_t)(SPLASH_SCREEN_DURATION_SECONDS * ((GetVideoMode() == MODE_PAL) ? PAL_FRAMES_PER_SECOND : NTSC_FRAMES_PER_SECOND));

	load_result = cd_load_image("\\ASSETS\\IMG\\CORPLOGO.TIM", &logo_texture);
	if (load_result != 0)
	{
		printf("Error cargando pantalla de presentacion (codigo %d)\n", load_result);
		return;
	}

	/* La imagen de 320 px cruza el limite de 256 px de una pagina de textura. */
	CD_TEXTURE logo_right_texture = logo_texture;
	if (cd_texture_advance_x(&logo_right_texture, 256) != 0)
	{
		printf("Error: formato no compatible en Osos-dormidos-logo.tim\n");
		return;
	}

	for (uint16_t frame = 0; frame < duration_frames; frame++)
	{
		render_sprt(logo_texture, 0, 0, 256, 240, 0, 0, 128, 128, 128);
		render_sprt(logo_right_texture, 256, 0, 64, 240, 0, 0, 128, 128, 128);
		graphic_display();
	}
}
