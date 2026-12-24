#include <stdint.h>
#include <stdio.h>
#include <psxgpu.h>
#include <psxpad.h>

#include "menu.h"
#include "../engine/audio.h"
#include "../engine/cd_loader.h"
#include "../engine/game_settings.h"
#include "../engine/input.h"
#include "../graphics/graphic.h"
#include "../helpers/utils.h"

#define MENU_FADE_DURATION_FRAMES 100

GameState menu_display()
{

    GameState currentState = GAME_STATE_MENU;

    graphic_init();
    input_init();

    // Menu infinite till option selected
    uint8_t menuActive = 1;
    uint16_t fade_in_frame = 0;
    uint16_t fade_out_frame = MENU_FADE_DURATION_FRAMES;

    // Selector vars
    uint8_t settings_visible = 0;
    uint8_t selected_y;
    uint8_t selected_option = 0;
    // Rect selector animation vars (punto fijo Q8: 0..256, sin floats)
    RGBColor SELECTOR_COLOR_1 = {255, 0, 0};
    RGBColor SELECTOR_COLOR_2 = {68, 12, 8};
    RGBColor selector_color = SELECTOR_COLOR_1;
    int16_t factor_q8 = 0;
    int16_t velocity_q8 = 5;
    int8_t direction = 1;

    CD_TEXTURE image_texture;
    cd_load_image("\\ASSETS\\IMG\\MAINMENU.TIM", &image_texture);
    CD_TEXTURE image_right_texture = image_texture;
    if (cd_texture_advance_x(&image_right_texture, 256) != 0)
    {
        printf("Error: formato no compatible en MAINMENU.TIM\n");
        return GAME_STATE_MENU;
    }

    CD_TEXTURE logo_texture;
    cd_load_image("\\ASSETS\\IMG\\LOGO.TIM", &logo_texture);

    /* Inicializacion del audio (idempotente): necesaria para la pista XA del menu. */
    if (audio_init() != AUDIO_OK)
    {
        printf("Error inicializando el sistema de audio en el menu\n");
    }

    /* Pista 1 de MUSIC.XA: musica del menu en loop desde el segundo 0. */
    if (audio_play_menu_music() != AUDIO_OK)
    {
        printf("Error iniciando la musica del menu\n");
    }

    uint16_t buttons_history[10] = {0};
    // Main cycle
    while (menuActive || fade_out_frame < MENU_FADE_DURATION_FRAMES)
    {
        /* Las lecturas de CD (logo) pueden interrumpir el XA; reanudarlo si hace
         * falta y aplicar el loop de la pista al llegar a su duracion. */
        audio_ensure_music();

        if (menuActive)
        {
            uint16_t held_buttons; // Not used in this page
            uint16_t pressed_buttons;
            input_read(&held_buttons, &pressed_buttons, buttons_history);

            // Rect selector (punto fijo Q8)
            selector_color = interpolateColor(SELECTOR_COLOR_1, SELECTOR_COLOR_2, (uint16_t)factor_q8);
            factor_q8 += (int16_t)(velocity_q8 * direction);
            if (factor_q8 >= 256)
            {
                factor_q8 = 256;
                direction = -1;
            }
            else if (factor_q8 <= 0)
            {
                factor_q8 = 0;
                direction = 1;
            }

            // Buttons functions
            if (pressed_buttons & (PAD_UP | PAD_DOWN))
            {
                uint8_t previous_option = selected_option;

                if (pressed_buttons & PAD_UP && selected_option > 0)
                    selected_option--;
                else if (pressed_buttons & PAD_DOWN &&
                         selected_option < (settings_visible ? 1 : 2))
                    selected_option++;

                if (selected_option != previous_option)
                    sfx_menu_cursor();
            }
            if (settings_visible &&
                (pressed_buttons & (PAD_LEFT | PAD_RIGHT | PAD_CROSS)))
            {
                if (selected_option == 0)
                {
                    GameDifficulty difficulty = game_settings_get_difficulty();
                    game_settings_set_difficulty(
                        difficulty == GAME_DIFFICULTY_NORMAL
                            ? GAME_DIFFICULTY_HARD
                            : GAME_DIFFICULTY_NORMAL);
                }
                else
                {
                    GameLanguage language = game_settings_get_language();
                    game_settings_set_language(
                        language == GAME_LANGUAGE_POLITE
                            ? GAME_LANGUAGE_RUDE
                            : GAME_LANGUAGE_POLITE);
                }
                sfx_menu_confirm();
            }
            else if (settings_visible &&
                     (pressed_buttons & (PAD_CIRCLE | PAD_START)))
            {
                sfx_menu_cancel();
                settings_visible = 0;
                selected_option = 2;
            }
            else if (!settings_visible &&
                     (pressed_buttons & (PAD_CROSS | PAD_START)) &&
                     fade_in_frame >= MENU_FADE_DURATION_FRAMES)
            {
                sfx_menu_confirm();
                if (selected_option == 2)
                {
                    settings_visible = 1;
                    selected_option = 0;
                }
                else
                {
                    menuActive = 0;
                    fade_out_frame = 0;
                    currentState = selected_option == 1
                        ? GAME_STATE_CONTINUE
                        : GAME_STATE_GAME;
                }
            }
        }

        if (menuActive)
        {
            graphic_fade_overlay(graphic_fade_in_level(fade_in_frame, MENU_FADE_DURATION_FRAMES));
            if (fade_in_frame < MENU_FADE_DURATION_FRAMES)
                fade_in_frame++;
        }
        else
        {
            graphic_fade_overlay(graphic_fade_out_level(fade_out_frame, MENU_FADE_DURATION_FRAMES));
            fade_out_frame++;
        }

        if (settings_visible)
        {
            render_sprt(logo_texture, 32, 20, 256, 64, 0, 0, 128, 128, 128);
            render_text(104, 92, 0, "CONFIGURACION");
            render_text(72, 118, 0, "DIFICULTAD");
            render_text(
                176, 118, 0,
                game_settings_get_difficulty() == GAME_DIFFICULTY_NORMAL ? "NORMAL" : "NIVEL 33");
            render_text(72, 150, 0, "LENGUAJE");
            render_text(
                176, 150, 0,
                game_settings_get_language() == GAME_LANGUAGE_POLITE ? "EDUCADO" : "LEPERO");
            selected_y = selected_option == 0 ? 112 : 144;
            render_rect(
                48, selected_y, 224, 24,
                selector_color.r, selector_color.g, selector_color.b);
            render_text(58, selected_y + 6, 0, ">");
        }
        else
        {
            render_sprt(logo_texture, 32, 32, 256, 64, 0, 0, 128, 128, 128);
            render_text(112, 120, 0, "INICIAR JUEGO");
            render_text(112, 140, 0, "CONTINUAR");
            render_text(112, 160, 0, "CONFIGURACION");
            switch (selected_option)
            {
            case 0:
                selected_y = 115;
                break;
            case 1:
                selected_y = 135;
                break;
            case 2:
                selected_y = 155;
                break;
            default:
                selected_y = 115;
                break;
            }

            render_rect(
                76, selected_y, 168, 20,
                selector_color.r, selector_color.g, selector_color.b);
            render_text(92, selected_y + 4, 0, ">");
        }

        render_sprt_z(image_texture, 0, 0, 256, 240, 0, 0, 128, 128, 128, Z_BG_IMG);
		render_sprt_z(image_right_texture, 256, 0, 64, 240, 0, 0, 128, 128, 128, Z_BG_IMG);

        graphic_display();
    }

    return currentState;
}