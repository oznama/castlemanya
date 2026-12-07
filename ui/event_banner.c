#include "event_banner.h"

#include <stdio.h>
#include <string.h>
#include <psxgpu.h>
#include <psxpad.h>
#include "frame.h"
#include "../graphics/graphic.h"
#include "../gameplay/misc.h"
#include "../gameplay/npc.h"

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
static ActiveConversation s_conv;

void event_banner_init(void)
{
    s_banner.type = EVENT_BANNER_NONE;
    s_banner.timer = 0;
    s_banner.duration = 0;
    s_banner.title[0] = '\0';
    s_banner.subtitle[0] = '\0';
    s_banner.active = 0;
    s_banner.open_elapsed = 0;

    memset(&s_conv, 0, sizeof(s_conv));
}

void event_banner_start_conversation(
    uint16_t dialog_id,
    uint8_t portrait_id,
    const char *speaker_name,
    const char *const *lines,
    uint8_t line_count)
{
    s_banner.type = EVENT_BANNER_CONVERSATION;
    s_banner.duration = 0;
    s_banner.timer = 0;
    s_banner.active = 1;
    s_banner.open_elapsed = 0;

    s_conv.dialog_id = dialog_id;
    s_conv.portrait_id = portrait_id;
    s_conv.current_line = 0;

    if (line_count > CONVERSATION_MAX_LINES)
    {
        line_count = CONVERSATION_MAX_LINES;
    }
    s_conv.line_count = line_count;

    if (speaker_name)
    {
        strncpy(s_conv.speaker_name, speaker_name, CONVERSATION_MAX_SPEAKER_LEN - 1);
        s_conv.speaker_name[CONVERSATION_MAX_SPEAKER_LEN - 1] = '\0';
    }
    else
    {
        s_conv.speaker_name[0] = '\0';
    }

    for (uint8_t i = 0; i < line_count; i++)
    {
        s_conv.lines[i] = (lines && lines[i]) ? lines[i] : "";
    }

    if (line_count > 0 && s_conv.lines[0])
    {
        strncpy(s_conv.current_text, s_conv.lines[0], CONVERSATION_MAX_LINE_LEN - 1);
        s_conv.current_text[CONVERSATION_MAX_LINE_LEN - 1] = '\0';
    }
    else
    {
        s_conv.current_text[0] = '\0';
    }

    /* Sincronizar título y subtítulo */
    strncpy(s_banner.title, s_conv.speaker_name, BANNER_MAX_TITLE_LEN - 1);
    s_banner.title[BANNER_MAX_TITLE_LEN - 1] = '\0';
    strncpy(s_banner.subtitle, s_conv.current_text, BANNER_MAX_SUBTITLE_LEN - 1);
    s_banner.subtitle[BANNER_MAX_SUBTITLE_LEN - 1] = '\0';
}

const ActiveConversation *event_banner_get_conversation(void)
{
    if (s_banner.active && s_banner.type == EVENT_BANNER_CONVERSATION)
    {
        return &s_conv;
    }
    return NULL;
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

    if (s_banner.type == EVENT_BANNER_CONVERSATION)
    {
        if (s_banner.open_elapsed < BANNER_ANIM_STEPS)
            s_banner.open_elapsed++;

        if (pressed_buttons & PAD_CROSS)
        {
            /* Avanzar a la siguiente línea si existen más disponibles */
            if (s_conv.current_line + 1 < s_conv.line_count)
            {
                s_conv.current_line++;
                const char *next_line = s_conv.lines[s_conv.current_line];
                if (next_line)
                {
                    strncpy(s_conv.current_text, next_line, CONVERSATION_MAX_LINE_LEN - 1);
                    s_conv.current_text[CONVERSATION_MAX_LINE_LEN - 1] = '\0';
                }
                else
                {
                    s_conv.current_text[0] = '\0';
                }

                strncpy(s_banner.subtitle, s_conv.current_text, BANNER_MAX_SUBTITLE_LEN - 1);
                s_banner.subtitle[BANNER_MAX_SUBTITLE_LEN - 1] = '\0';
            }
            else
            {
                /* Llegó al final de la conversación: cerrar de forma limpia */
                s_banner.active = 0;
                s_banner.type = EVENT_BANNER_NONE;
                memset(&s_conv, 0, sizeof(s_conv));
            }
        }
        return;
    }

    if (s_banner.type == EVENT_BANNER_MESSAGE)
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

/* Divide texto en dos filas seguras respetando límites de caracteres y palabras */
static void split_text_rows(const char *text, char *row1, char *row2, int max_row_len)
{
    if (!text || text[0] == '\0')
    {
        row1[0] = '\0';
        row2[0] = '\0';
        return;
    }

    int len = (int)strlen(text);
    if (len <= max_row_len)
    {
        strncpy(row1, text, max_row_len);
        row1[max_row_len] = '\0';
        row2[0] = '\0';
        return;
    }

    /* Buscar último espacio dentro del límite de la primera fila */
    int split_idx = max_row_len;
    while (split_idx > 0 && text[split_idx] != ' ')
    {
        split_idx--;
    }

    if (split_idx == 0)
    {
        split_idx = max_row_len;
    }

    int i = 0;
    for (i = 0; i < split_idx && i < max_row_len; i++)
    {
        row1[i] = text[i];
    }
    row1[i] = '\0';

    int start_r2 = split_idx;
    while (text[start_r2] == ' ' && start_r2 < len)
    {
        start_r2++;
    }

    int j = 0;
    while (start_r2 < len && j < max_row_len)
    {
        row2[j++] = text[start_r2++];
    }
    row2[j] = '\0';
}

/* Renderiza el banner superior de diálogo con espacio para retrato y nombre */
static void event_banner_render_conversation(void)
{
    const int target_w = 296;
    const int target_h = 72;
    int elapsed = s_banner.open_elapsed;
    int current_w = target_w;
    int current_h = target_h;

    if (elapsed < BANNER_ANIM_STEPS)
    {
        current_w = (target_w * (elapsed + 1)) / BANNER_ANIM_STEPS;
        current_h = (target_h * (elapsed + 1)) / BANNER_ANIM_STEPS;
    }

    if (current_w < 16)
        current_w = 16;
    if (current_h < 8)
        current_h = 8;

    /* Posicionado en la parte superior de la pantalla */
    int box_x = (SCREEN_XRES - current_w) / 2;
    int box_y = 10 + (target_h - current_h) / 2;

    /* Marco gótico SotN */
    ui_frame_draw(box_x, box_y, current_w, current_h, 16, 18, 36);

    if (current_w >= (target_w * 3) / 4)
    {
        int text_x = box_x + 12;

        /* Espacio estable para el retrato */
        if (s_conv.portrait_id != 0)
        {
            int portrait_x = box_x + 4;
            int portrait_y = box_y + 4;

            /* Bisel oscuro para el retrato */
            render_rect(portrait_x - 1, portrait_y - 1, 66, 66, 8, 10, 20);

            /* Renderizado delegando al módulo del personaje sin poseer texturas */
            npc_render_portrait(s_conv.portrait_id, portrait_x, portrait_y);

            text_x = portrait_x + 64 + 8;
        }

        int max_text_w = (box_x + current_w) - text_x - 10;
        int max_chars = max_text_w / 8;
        if (max_chars > (CONVERSATION_MAX_LINE_LEN - 1))
            max_chars = CONVERSATION_MAX_LINE_LEN - 1;

        /* Nombre del hablante con línea de acento */
        if (s_conv.speaker_name[0] != '\0')
        {
            render_text(text_x, box_y + 8, 0, s_conv.speaker_name);

            int name_w = (int)strlen(s_conv.speaker_name) * 8;
            int line_w = name_w < 48 ? 48 : name_w;
            if (line_w > max_text_w)
                line_w = max_text_w;
            render_rect(text_x, box_y + 19, line_w, 1, 178, 148, 88);
        }

        /* Texto de diálogo dividido en dos filas seguras si es extenso */
        char row1[CONVERSATION_MAX_LINE_LEN];
        char row2[CONVERSATION_MAX_LINE_LEN];
        split_text_rows(s_conv.current_text, row1, row2, max_chars);

        if (row1[0] != '\0')
            render_text(text_x, box_y + 24, 0, row1);
        if (row2[0] != '\0')
            render_text(text_x, box_y + 38, 0, row2);

        /* Indicación visual de avance o cierre con PAD_CROSS */
        if (s_conv.current_line + 1 < s_conv.line_count)
        {
            int prompt_x = box_x + current_w - 74;
            int prompt_y = box_y + current_h - 15;
            misc_render_icon(prompt_x, prompt_y, 112, 144, 9, 9);
            render_text(prompt_x + 12, prompt_y + 1, 0, "AVANZAR");
        }
        else
        {
            int prompt_x = box_x + current_w - 66;
            int prompt_y = box_y + current_h - 15;
            misc_render_icon(prompt_x, prompt_y, 112, 144, 9, 9);
            render_text(prompt_x + 12, prompt_y + 1, 0, "CERRAR");
        }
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
    else if (s_banner.type == EVENT_BANNER_CONVERSATION)
    {
        event_banner_render_conversation();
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
