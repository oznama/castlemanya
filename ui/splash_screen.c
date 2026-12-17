#include <stdint.h>
#include <stdio.h>

#include "splash_screen.h"

#include "../engine/cd_loader.h"
#include "../graphics/graphic.h"

#define SPLASH_SCREEN_DURATION_FRAMES 120

void splash_screen_display(void)
{
	CD_TEXTURE logo_texture;
	int load_result;

	graphic_init();

	load_result = cd_load_image("\\ASSETS\\IMG\\CORPLOGO.TIM", &logo_texture);
	if (load_result != 0)
	{
		printf("Error cargando pantalla de presentacion (codigo %d)\n", load_result);
		return;
	}

	if ((logo_texture.mode & 3) != 2)
	{
		printf("Error: Osos-dormidos-logo.tim debe usar color de 16 bits\n");
		return;
	}

	/* La imagen de 320 px cruza el limite de 256 px de una pagina de textura. */
	CD_TEXTURE logo_right_texture = logo_texture;
	logo_right_texture.image_x += 256;

	for (uint16_t frame = 0; frame < SPLASH_SCREEN_DURATION_FRAMES; frame++)
	{
		render_sprt(logo_texture, 0, 0, 256, 240, 0, 0, 128, 128, 128);
		render_sprt(logo_right_texture, 256, 0, 64, 240, 0, 0, 128, 128, 128);
		graphic_display();
	}
}
