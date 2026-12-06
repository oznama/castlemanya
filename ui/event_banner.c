#include "event_banner.h"

#include <stdio.h>
#include <string.h>
#include <psxgpu.h>
#include <psxpad.h>
#include "frame.h"
#include "../graphics/graphic.h"
#include "../gameplay/misc.h"

#define BANNER_MAX_TITLE_LEN 32
#define BANNER_MAX_SUBTITLE_LEN 32
#define BANNER_ANIM_STEPS 6

typedef struct
{
    EventBannerType type;
    uint16_t timer;
    uint16_t duration;
    char title[BANNER_MAX_TITLE_LEN];
    char subtitle[BANNER_MAX_SUBTITLE_LEN];
    uint8_t active;
    uint8_t open_elapsed;
} EventBannerState;

static EventBannerState s_banner;

void event_banner_init(void)
{
    s_banner.type = EVENT_BANNER_NONE;
    s_banner.timer = 0;
    s_banner.duration = 0;
    s_banner.title[0] = '\0';
    s_banner.subtitle[0] = '\0';
    s_banner.active = 0;
    s_banner.open_elapsed = 0;
}

void event_banner_trigger(EventBannerType type, const char *title, const char *subtitle, uint16_t duration_frames)
{
    s_banner.type = type;
    s_banner.duration = duration_frames > 0 ? duration_frames : 60;
    s_banner.timer = s_banner.duration;
    s_banner.active = 1;
    s_banner.open_elapsed = 0;

    if (title)
    {
        strncpy(s_banner.title, title, BANNER_MAX_TITLE_LEN - 1);
        s_banner.title[BANNER_MAX_TITLE_LEN - 1] = '\0';
    }
    else
    {
        s_banner.title[0] = '\0';
    }

    if (subtitle)
    {
        strncpy(s_banner.subtitle, subtitle, BANNER_MAX_SUBTITLE_LEN - 1);
        s_banner.subtitle[BANNER_MAX_SUBTITLE_LEN - 1] = '\0';
    }
    else
    {
        s_banner.subtitle[0] = '\0';
    }
}

uint8_t event_banner_is_active(void)
{
    return s_banner.active;
}

void event_banner_update(uint16_t pressed_buttons)
{
    if (!s_banner.active)
        return;

    if (s_banner.type == EVENT_BANNER_MESSAGE || s_banner.type == EVENT_BANNER_CONVERSATION)
    {
        if (pressed_buttons & PAD_CROSS)
        {
            s_banner.active = 0;
            s_banner.type = EVENT_BANNER_NONE;
            return;
        }

        if (s_banner.open_elapsed < BANNER_ANIM_STEPS)
            s_banner.open_elapsed++;

        return;
    }

    if (s_banner.timer > 0)
    {
        s_banner.timer--;
        if (s_banner.timer == 0)
        {
            s_banner.active = 0;
            s_banner.type = EVENT_BANNER_NONE;
        }
    }
    else
    {
        s_banner.active = 0;
        s_banner.type = EVENT_BANNER_NONE;
    }
}

void event_banner_render(void)
{
    if (!s_banner.active)
        return;

    /* Capa oscura semitransparente para oscurecer suavemente el fondo */
    // graphic_fade_overlay(1); // Lo usaremos para mostrar el mapa

    uint16_t elapsed = s_banner.duration - s_banner.timer;

    if (s_banner.type == EVENT_BANNER_LEVEL_UP || s_banner.type == EVENT_BANNER_LIFE_UP)
    {
        int title_len = (int)strlen(s_banner.title);
        int title_x = (SCREEN_XRES - (title_len * 8)) / 2;
        render_text_wave(title_x, 116, 0, s_banner.title, (uint8_t)elapsed);
    }
    else
    {

        /* 1. Cálculo de animación de apertura / cierre en los bordes de tiempo */
        const int target_w = 230;
        const int target_h = 46;
        int current_w = target_w;
        int current_h = target_h;

        if ( s_banner.type == EVENT_BANNER_MESSAGE ) elapsed = s_banner.open_elapsed;

        if (elapsed < BANNER_ANIM_STEPS)
        {
            current_w = (target_w * (elapsed + 1)) / BANNER_ANIM_STEPS;
            current_h = (target_h * (elapsed + 1)) / BANNER_ANIM_STEPS;
        }
        else if (s_banner.type != EVENT_BANNER_MESSAGE && s_banner.timer < BANNER_ANIM_STEPS)
        {
            current_w = (target_w * s_banner.timer) / BANNER_ANIM_STEPS;
            current_h = (target_h * s_banner.timer) / BANNER_ANIM_STEPS;
        }

        if (current_w < 16)
            current_w = 16;
        if (current_h < 8)
            current_h = 8;

        int box_x = (SCREEN_XRES - current_w) / 2;
        int box_y = 92 + (target_h - current_h) / 2;

        /* 2. Dibujar marco con la paleta gótica SotN */
        ui_frame_draw(box_x, box_y, current_w, current_h, 16, 18, 36);

        /* 3. Renderizar texto si la caja ya abrió lo suficiente */
        if (current_w >= (target_w * 3) / 4)
        {
            int title_len = (int)strlen(s_banner.title);
            int subtitle_len = (int)strlen(s_banner.subtitle);

            /* Cada caracter de FntSort mide aproximadamente 8 pixeles de ancho */
            int title_x = (SCREEN_XRES - (title_len * 8)) / 2;
            int sub_x = (SCREEN_XRES - (subtitle_len * 8)) / 2;

            if (title_len > 0 && subtitle_len > 0)
            {
                render_text(title_x, box_y + 10, 0, s_banner.title);
                render_text(sub_x, box_y + 26, 0, s_banner.subtitle);
            }
            else if (title_len > 0)
            {
                render_text(title_x, box_y + 18, 0, s_banner.title);
            }

            if ((s_banner.type == EVENT_BANNER_MESSAGE || s_banner.type == EVENT_BANNER_CONVERSATION) && current_w >= (target_w * 3) / 4)
            {
                int icon_x = box_x + current_w - 9 - 8;
                int icon_y = box_y + current_h - 9 - 6;

                misc_render_icon(icon_x, icon_y, 112, 144, 9, 9);
            }
        }
    }
}

const char *event_banner_get_relic_name(uint8_t relic_type)
{
    switch (relic_type)
    {
    case RELIC_VAMPIRE_KILLER:
        return "VAMPIRE KILLER";
    case RELIC_DOBLE_JUMP:
        return "LEAP STONE";
    case RELIC_CROSS:
        return "HOLY CROSS";
    case RELIC_TAROT_CARD:
        return "TAROT CARD";
    case RELIC_HIGH_JUMP:
        return "GRAVITY BOOTS";
    case RELIC_IORI_HIDEOUT_KEY:
        return "FREAK'S LAIR KEY";
    default:
        return "ANCIENT RELIC";
    }
}
