#include <stdio.h>
#include <psxgpu.h>
#include <psxpad.h>

#include "gameplay.h"
#include "pause_menu.h"
#include "event_banner.h"
#include "../engine/cd_loader.h"
#include "../engine/input.h"
#include "../engine/loader.h"
#include "../gameplay/many.h"
#include "../gameplay/oziel.h" // TODO cambiar a mecanismo para npc asi como misc y enemies
#include "../graphics/door.h"
#include "../graphics/graphic.h"
#include "../helpers/level/level_generator.h"
#include "../helpers/level/level_manager.h"

static void gameplay_render_room(
    uint8_t currentLevel,
    uint8_t currentRoom,
    DynamicLevel *current_level,
    MANY_OBJECT *many_ptr,
    uint8_t fade_level)
{
    int32_t cam_x;
    int32_t cam_y;
    char buffer[32];

    /* Debe agregarse antes del escenario para que quede visualmente encima. */
    graphic_fade_overlay(fade_level);

	/* 3. Actualizar y obtener cámara del nivel */
    level_update_camera(
        current_level,
        many_ptr->x,
        many_ptr->y >> 8,
        MANY_COLLISION_WIDTH,
        MANY_COLLISION_HEIGHT);

    level_get_camera_pos(current_level, &cam_x, &cam_y);

	/* 4. Renderizar nivel */
    level_render(current_level);

	/* 5. Renderizar jugador Many */
    many_render_in_camera(cam_x, cam_y);

	/* 6. Renderizar entidades del nivel (misceláneos, reliquias, enemigos y combate) */
    level_manager_render_entities(currentLevel, currentRoom, cam_x, cam_y, many_ptr);
	if (currentLevel == 1 && currentRoom == 3) { // TODO cambiar a mecanismo para npc asi como misc y enemies
		oziel_render(190, 128);
		oziel_render_face(190 ,32);
	}

	render_health_bar(many_ptr->max_hp, many_ptr->hp, many_ptr->max_mp, many_ptr->mp);

    sprintf(buffer, "X:%d", many_ptr->x);
    render_text(10, 230, 0, buffer);
    sprintf(buffer, "Y:%d", many_ptr->y >> 8);
    render_text(70, 230, 0, buffer);

    sprintf(buffer, "Level:%d", currentLevel);
    render_text(140, 230, 0, buffer);
    sprintf(buffer, "Room:%d", currentRoom);
    render_text(210, 230, 0, buffer);

    /* 7. Si hay un aviso en pantalla estilo SotN (Level Up, Relic, Life Up), renderizar su marco y texto */
    if (event_banner_is_active())
    {
        event_banner_render();
    }

    graphic_display();
}

void gameplay_main(uint8_t currentLevel, uint8_t currentRoom)
{
	graphic_init();
	input_init();
	many_init();
	oziel_init(); // TODO cambiar a mecanismo para npc asi como misc y enemies
	door_init();
	misc_init();
	enemy_system_init(currentLevel, currentRoom); // TODO Ajustar el sistema de carga de enemigos
	event_banner_init();

	uint8_t fade_in_pending = 0;
	uint8_t spawn_at_exit = 0;
	int32_t custom_spawn_x = -1;
	int32_t custom_spawn_y = -1;
	uint8_t previous_level = 0;

	while (currentLevel >= 1 && currentLevel <= LEVELS_COUNT)
	{
		/* Solo mostrar pantalla de carga cuando se entra a un nuevo mundo/nivel */
		if (currentLevel != previous_level)
		{
			loader_show();
			previous_level = currentLevel;
		}

		/* 1. Cargar texturas (si es nuevo nivel) y generar la habitación actual vía level_manager */
		if (level_manager_load_room(currentLevel, currentRoom) != 0)
		{
			printf("Error al cargar Room %d del Nivel %d\n", currentRoom, currentLevel);
			return;
		}

		/* 2. Ubicar a Many en la posición de spawn adecuada */
		level_manager_spawn_player(currentLevel, currentRoom, spawn_at_exit, custom_spawn_x, custom_spawn_y);
		custom_spawn_x = -1;
		custom_spawn_y = -1;

		DynamicLevel *current_level = level_manager_get_current_level();
		MANY_OBJECT *many_ptr = many_get_instance();

		if (fade_in_pending)
		{
			for (uint8_t level = GRAPHIC_FADE_STEPS; level > 0; level--)
			{
				gameplay_render_room(
					currentLevel, currentRoom, current_level, many_ptr, level);
			}

			gameplay_render_room(
				currentLevel, currentRoom, current_level, many_ptr, 0);

			fade_in_pending = 0;
		}

		uint16_t buttons_history[10] = {0};
		char buffer[32];
		LevelTransitionResult transition = {0};

		/* Bucle principal de gameplay para el cuarto actual */
		for (;;)
		{
			uint16_t held_buttons;
			uint16_t pressed_buttons;
			input_read(&held_buttons, &pressed_buttons, buttons_history);

			const char *opening_message = NULL;
			uint8_t opening_animating = level_manager_update_opening_activations(many_ptr, &opening_message);

			if (opening_message && !event_banner_is_active())
			{
				event_banner_trigger(EVENT_BANNER_MESSAGE, opening_message, NULL, 0);
			}

			/* 1. Menú de pausa con START */
			if ((pressed_buttons & PAD_START) && !event_banner_is_active() && !opening_animating)
			{
				pause_menu_display(many_ptr);
				continue;
			}

			/* 2. Congelamiento / Hitstop por evento en pantalla estilo SotN */
			if (event_banner_is_active())
			{
				event_banner_update(pressed_buttons);
			}
			else if (!opening_animating)
			{
				/* 3. Actualizar físicas y colisiones de Many */
				many_update_in_level(held_buttons, pressed_buttons, buttons_history, current_level);

				/* 4. Evaluar transiciones (puertas o bordes/huecos) usando enteros optimizados */
				transition = level_manager_check_transitions(currentLevel, currentRoom);
				if (transition.triggered)
				{
					break;
				}
			}

			gameplay_render_room(currentLevel, currentRoom, current_level, many_ptr, 0);
		}

		/* Animación automática al cruzar puertas (si aplica) */
		if (transition.door_transition != TRANSITION_NONE)
		{
			level_manager_play_door_transition(&transition);
		}

		for (uint8_t level = 1; level <= GRAPHIC_FADE_STEPS; level++)
		{
			gameplay_render_room(
				currentLevel, currentRoom, current_level, many_ptr, level);
		}

		/* Presenta una pantalla completamente negra antes de cargar el siguiente cuarto. */
		gameplay_render_room(
			currentLevel, currentRoom, current_level, many_ptr, GRAPHIC_FADE_BLACK);

		fade_in_pending = 1;

		/* Aplicar destinos para el siguiente ciclo de habitación/nivel */
		currentLevel = transition.target_level;
		currentRoom = transition.target_room;
		spawn_at_exit = transition.spawn_at_exit;
		custom_spawn_x = transition.custom_spawn_x;
		custom_spawn_y = transition.custom_spawn_y;
	}
}
