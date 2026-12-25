#include <stdio.h>
#include <psxgpu.h>
#include <psxpad.h>

#include "gameplay.h"
#include "pause_menu.h"
#include "event_banner.h"
#include "../engine/audio.h"
#include "../engine/cd_loader.h"
#include "../engine/input.h"
#include "../engine/loader.h"
#include "../gameplay/many.h"
#include "../gameplay/npc.h"
#include "../graphics/door.h"
#include "../graphics/graphic.h"
#include "../helpers/level/level_generator.h"
#include "../helpers/level/level_manager.h"
#include "../gameplay/event_system.h"

static void gameplay_render_room(
    uint8_t currentLevel,
    uint8_t currentRoom,
    DynamicLevel *current_level,
    MANY_OBJECT *many_ptr,
    uint8_t fade_level,
    const NpcInteractTarget *prompt_target)
{
    int32_t cam_x;
    int32_t cam_y;
    char buffer[32];

    /* Debe agregarse antes del escenario para que quede visualmente encima. */
    graphic_fade_overlay(fade_level);

	/* 3. Actualizar y obtener cámara del nivel */
    if (many_ptr->current_state != MANY_STATE_DIED)
	{
		level_update_camera(current_level, many_ptr->x, many_ptr->y >> 8, MANY_COLLISION_WIDTH, MANY_COLLISION_HEIGHT);
	}

    level_get_camera_pos(current_level, &cam_x, &cam_y);

	/* 4. Renderizar nivel */
    level_render(current_level);

	/* 5. Renderizar jugador Many */
    many_render_in_camera(cam_x, cam_y);

	/* 6. Renderizar entidades del nivel (misceláneos, reliquias, enemigos y combate) */
    level_manager_render_entities(currentLevel, currentRoom, cam_x, cam_y, many_ptr);

    /* Renderizar indicación visual de interacción con NPC si corresponde */
    if (prompt_target && fade_level == 0 && !event_banner_is_active())
    {
        npc_render_prompt(prompt_target, cam_x, cam_y);
    }

	if (!event_banner_get_conversation())
	{
		render_health_bar(
            many_ptr->max_hp, many_ptr->hp,
            many_ptr->max_mp, many_ptr->mp,
            many_ptr->max_stress, many_ptr->stress);
	}

    // sprintf(buffer, "X:%d", many_ptr->x);
    // render_text(10, 230, 0, buffer);
    // sprintf(buffer, "Y:%d", many_ptr->y >> 8);
    // render_text(70, 230, 0, buffer);

    // sprintf(buffer, "Level:%d", currentLevel);
    // render_text(140, 230, 0, buffer);
    // sprintf(buffer, "Room:%d", currentRoom);
    // render_text(210, 230, 0, buffer);

    /* 7. Si hay un aviso en pantalla estilo SotN (Level Up, Relic, Life Up), renderizar su marco y texto */
    if (event_banner_is_active())
    {
        event_banner_render();
    }

    graphic_display();
}

/* Oscurece progresivamente la pantalla y presenta un ultimo frame completamente negro */
static void gameplay_fade_to_black(
    uint8_t currentLevel,
    uint8_t currentRoom,
    DynamicLevel *current_level,
    MANY_OBJECT *many_ptr)
{
    for (uint8_t level = 1; level <= GRAPHIC_FADE_STEPS; level++)
    {
        gameplay_render_room(
            currentLevel, currentRoom, current_level, many_ptr, level, NULL);
    }

    gameplay_render_room(
        currentLevel, currentRoom, current_level, many_ptr, GRAPHIC_FADE_BLACK, NULL);
}

static void on_event_system_action(const GameEventAction *action)
{
    if (!action)
        return;

    if (action->type == EVENT_ACTION_SET_ENTITY_VISIBILITY)
    {
        level_manager_apply_entity_visibility(
            action->data.entity_visibility.level,
            action->data.entity_visibility.room,
            action->data.entity_visibility.entity_id,
            action->data.entity_visibility.visible);
    }
    else if (action->type == EVENT_ACTION_ENABLE_OBJECT)
    {
        level_manager_apply_object_state(
            action->data.object_state.level,
            action->data.object_state.room,
            action->data.object_state.object_id,
            action->data.object_state.active);
    }
    else if (action->type == EVENT_ACTION_SET_OPENING_ACTIVE)
    {
        LevelBorderSide side;

        switch (action->data.opening_state.side)
        {
        case GAME_EVENT_OPENING_WALL_LEFT:
            side = LEVEL_BORDER_SIDE_WALL_LEFT;
            break;
        case GAME_EVENT_OPENING_WALL_RIGHT:
            side = LEVEL_BORDER_SIDE_WALL_RIGHT;
            break;
        default:
            printf(
                "Error: lado de abertura de evento invalido (%u)\n",
                (unsigned)action->data.opening_state.side);
            return;
        }

        if (level_manager_request_opening_state(
                action->data.opening_state.level,
                action->data.opening_state.room,
                side,
                action->data.opening_state.opening_index,
                action->data.opening_state.active) != 0)
        {
            printf(
                "Error: no se pudo solicitar cambio de abertura "
                "(L:%u R:%u lado:%u abertura:%u activo:%u)\n",
                (unsigned)action->data.opening_state.level,
                (unsigned)action->data.opening_state.room,
                (unsigned)side,
                (unsigned)action->data.opening_state.opening_index,
                (unsigned)action->data.opening_state.active);
        }
    }
}

GameState gameplay_main(uint8_t *currentLevel_inout, uint8_t *currentRoom_inout)
{
	uint8_t currentLevel = *currentLevel_inout;
	uint8_t currentRoom = *currentRoom_inout;
	GameState result = GAME_STATE_GAME;

	graphic_init();
	level_manager_invalidate_texture_cache();
	input_init();

	/* Idempotente: si main ya lo inicializo, no repite SpuInit ni la carga del VAG. */
	if (audio_init() != AUDIO_OK)
	{
		printf("Error inicializando el sistema de audio\n");
	}

	many_load_assets();
	misc_init();
	event_banner_init();
	event_system_init();
	event_system_set_action_handler(on_event_system_action);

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

		/* Las lecturas de enemigos/recursos comparten el lector con el XA. */
		if (audio_pause_music() != AUDIO_OK)
		{
			printf("Error pausando la musica antes de cargar recursos\n");
		}

		if (enemy_system_init(currentLevel, currentRoom) != 0)
		{
			printf("Error cargando recursos de enemigos de Room %u, Level %u\n",
				(unsigned)currentRoom, (unsigned)currentLevel);
			break;
		}

		/* 1. Cargar texturas (si es nuevo nivel) y generar la habitación actual vía level_manager */
		if (level_manager_load_room(currentLevel, currentRoom) != 0)
		{
			printf("Error al cargar Room %d del Nivel %d\n", currentRoom, currentLevel);
			break;
		}

		if (!many_load_face())
		{
			printf("Error cargando el retrato de Many desde Many-face.tim\n");
			break;
		}

		DynamicLevel *current_level = level_manager_get_current_level();
		if (current_level->door_count > 0)
		{
			door_init();
		}

		/* Elegir la musica XA del nivel/habitacion tras cargar los recursos.
		 * Si estaba pausada, el cambio de canal se aplica al reanudarla abajo. */
		if (audio_set_level_music(currentLevel, currentRoom) != AUDIO_OK)
		{
			printf("Error iniciando la musica del Nivel %u Room %u\n",
				(unsigned)currentLevel, (unsigned)currentRoom);
		}
		if (audio_resume_music() != AUDIO_OK)
		{
			printf("Error reanudando la musica tras cargar recursos\n");
		}

		/* 2. Ubicar a Many en la posición de spawn adecuada */
		level_manager_spawn_player(currentLevel, currentRoom, spawn_at_exit, custom_spawn_x, custom_spawn_y);
		custom_spawn_x = -1;
		custom_spawn_y = -1;

		MANY_OBJECT *many_ptr = many_get_instance();

		if (fade_in_pending)
		{
			for (uint8_t level = GRAPHIC_FADE_STEPS; level > 0; level--)
			{
				gameplay_render_room(
					currentLevel, currentRoom, current_level, many_ptr, level, NULL);
			}

			gameplay_render_room(
				currentLevel, currentRoom, current_level, many_ptr, 0, NULL);

			fade_in_pending = 0;
		}

		/* Emitir hecho de entrada a sala una vez completada la transicion */
		GameEventFact enter_fact = game_event_fact_room_enter(currentLevel, currentRoom);
		event_system_emit(&enter_fact);

		InputHistory buttons_history = {0};
		LevelTransitionResult transition = {0};
		uint8_t boss_death_lock_active = 0;
		uint8_t level_finished = 0;

		/* Bucle principal de gameplay para el cuarto actual */
		for (;;)
		{
			uint16_t held_buttons;
			uint16_t pressed_buttons;

			/* Las lecturas de CD (texturas, fondos, enemigos) pueden interrumpir el
			 * XA; reanudar la cancion deseada si se detuvo. Barato si sigue sonando. */
			audio_ensure_music();
			sfx_pickup_item_update();

			input_read(&held_buttons, &pressed_buttons, &buttons_history);

			/* 1. Prioridad máxima al banner activo: solo procesar diálogo/evento */
			if (event_banner_is_active())
			{
				uint8_t conversation_was_active = event_banner_get_conversation() != NULL;

				if (conversation_was_active)
				{
					many_update_idle_animation();
				}
				if (many_ptr->current_state == MANY_STATE_DIED)
				{
					if (many_update_in_level(0, 0, &buttons_history, current_level) == GAME_STATE_GAMEOVER)
					{
						result = GAME_STATE_GAMEOVER;
						level_finished = 1;
						break;
					}
				}
				event_banner_update(pressed_buttons);
				if (conversation_was_active && !event_banner_is_active())
				{
					/* Limpiar el estado del NPC al concluir la conversación */
					NpcInteractTarget target = {0};
					if (npc_find_interactable_in_current_room(many_ptr, &target))
					{
						npc_end_conversation(target.enemy);
					}
				}
				gameplay_render_room(currentLevel, currentRoom, current_level, many_ptr, 0, NULL);
				continue;
			}

			/* 2. Bloqueo de Many exclusivamente durante muerte de jefe */
			if (level_manager_is_boss_death_active())
			{
				if (!boss_death_lock_active)
				{
					many_change_state(MANY_STATE_IDLE);
					boss_death_lock_active = 1;
				}

				/* Bloquear controles, pero conservar gravedad y colisiones.
				 * Si el golpe final ocurre en salto o retroceso, Many debe
				 * seguir cayendo hasta una superficie durante la cinematica. */
				(void)many_update_in_level(0, 0, &buttons_history, current_level);
				gameplay_render_room(currentLevel, currentRoom, current_level, many_ptr, 0, NULL);
				continue;
			}
			else if (boss_death_lock_active)
			{
				boss_death_lock_active = 0;
			}

			/* 3. Actualizar aberturas si no hay banner */
			const char *opening_message = NULL;
			uint16_t opening_id = 0;
			uint8_t opening_animating = level_manager_update_opening_activations(many_ptr, &opening_message, &opening_id);

			if (opening_message)
			{
				event_banner_trigger_opening_message(opening_message, currentLevel, currentRoom, opening_id);
			}

			/* 3. Menú de pausa con START */
			if ((pressed_buttons & PAD_START) && !opening_animating && many_ptr->current_state != MANY_STATE_DIED)
			{
				if (audio_pause_music() != AUDIO_OK)
				{
					printf("Error pausando la musica\n");
				}
				pause_menu_display(many_ptr);
				if (audio_resume_music() != AUDIO_OK)
				{
					printf("Error reanudando la musica\n");
				}
				continue;
			}

			NpcInteractTarget prompt_target = {0};
			uint8_t has_prompt = 0;

			if (!opening_animating)
			{
				/* 4. Detección de NPC interactuable al alcance en coordenadas enteras del mundo */
				if (npc_find_interactable_in_current_room(many_ptr, &prompt_target))
				{
					has_prompt = 1;
					uint8_t auto_start = prompt_target.enemy->conversation_trigger == ENEMY_CONVERSATION_AUTO;

					if (auto_start || (pressed_buttons & PAD_CROSS))
					{
						/* Many adopta postura idle y se orienta hacia el NPC */
						many_change_state(MANY_STATE_IDLE);
						if (prompt_target.enemy)
						{
							many_ptr->direction = (many_ptr->x < (uint32_t)prompt_target.enemy->x) ? 1 : 0;
						}

						/* Iniciar conversación consumiendo el botón para que Many no salte
						 * y para que no se avance la primera línea en este frame */
						if (!npc_start_conversation(&prompt_target))
						{
							printf("Error iniciando dialogo NPC %u\n", (unsigned)prompt_target.dialog_id);
						}
						pressed_buttons &= (uint16_t)~PAD_CROSS;
						held_buttons &= (uint16_t)~PAD_CROSS;
						has_prompt = 0;
					}
				}

				if (!event_banner_is_active())
				{
					/* 5. Actualizar físicas y colisiones de Many */
					if (many_update_in_level(held_buttons, pressed_buttons, &buttons_history, current_level) == GAME_STATE_GAMEOVER)
					{
						/* La secuencia de muerte concluyo: no procesar transiciones */
						result = GAME_STATE_GAMEOVER;
						level_finished = 1;
						break;
					}

					/* 6. Evaluar transiciones (puertas o bordes/huecos) usando enteros optimizados */
					transition = level_manager_check_transitions(currentLevel, currentRoom);
					if (transition.triggered)
					{
						break;
					}
				}
			}

			gameplay_render_room(currentLevel, currentRoom, current_level, many_ptr, 0, has_prompt ? &prompt_target : NULL);
		}

		/* Sincroniza la ubicacion final antes de salir (por muerte o por bucle de nivel) */
		*currentLevel_inout = currentLevel;
		*currentRoom_inout = currentRoom;

		if (level_finished)
		{
			/* Presenta el ultimo frame e inicia el fade a negro.
			 * main() completa el fade antes de mostrar el menu principal. */
			gameplay_render_room(
				currentLevel, currentRoom, current_level, many_ptr, GRAPHIC_FADE_BLACK, NULL);
			break;
		}

		/* Animación automática al cruzar puertas (si aplica) */
		if (transition.door_transition != TRANSITION_NONE)
		{
			level_manager_play_door_transition(&transition);
		}

		gameplay_fade_to_black(currentLevel, currentRoom, current_level, many_ptr);

		fade_in_pending = 1;

		/* Aplicar destinos para el siguiente ciclo de habitación/nivel */
		currentLevel = transition.target_level;
		currentRoom = transition.target_room;
		spawn_at_exit = transition.spawn_at_exit;
		custom_spawn_x = transition.custom_spawn_x;
		custom_spawn_y = transition.custom_spawn_y;
		*currentLevel_inout = currentLevel;
		*currentRoom_inout = currentRoom;
	}

	/* Al abandonar el nivel (salida, game over o error de carga) detener la musica. */
	audio_stop_music();

	return result;
}
