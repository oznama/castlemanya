#include <stdio.h>
#include <stdint.h>
#include <psxgpu.h>
#include <psxpad.h>

#include "pause_menu.h"
#include "../engine/input.h"
#include "../graphics/graphic.h"

extern const uint32_t many_tim[];

static CD_TEXTURE many_texture;
static uint8_t s_texture_loaded = 0;

static void pause_menu_load_texture(void)
{
    TIM_IMAGE tim;
    RECT rect;

    GetTimInfo(many_tim, &tim);

    rect = *tim.prect;
    LoadImage(&rect, tim.paddr);
    DrawSync(0);

    if (tim.mode & 0x8)
    {
        rect = *tim.crect;
        LoadImage(&rect, tim.caddr);
        DrawSync(0);
    }

    many_texture.mode = tim.mode;
    many_texture.image_x = tim.prect->x;
    many_texture.image_y = tim.prect->y;
    many_texture.clut_x = (tim.mode & 0x8) ? tim.crect->x : 0;
    many_texture.clut_y = (tim.mode & 0x8) ? tim.crect->y : 0;
    s_texture_loaded = 1;
}

static void pause_menu_draw_frame(int x, int y, int w, int h, int r_bg, int g_bg, int b_bg)
{
    /* Fondo interior de la caja */
    render_rect(x + 2, y + 2, w - 4, h - 4, r_bg, g_bg, b_bg);

    /* Borde exterior superior e inferior (acento dorado / ámbar claro) */
    render_rect(x, y, w, 2, 178, 148, 88);
    render_rect(x, y + h - 2, w, 2, 178, 148, 88);

    /* Borde exterior izquierdo y derecho */
    render_rect(x, y + 2, 2, h - 4, 178, 148, 88);
    render_rect(x + w - 2, y + 2, 2, h - 4, 178, 148, 88);

    /* Bisel interior más oscuro */
    render_rect(x + 2, y + 2, w - 4, 1, 80, 64, 32);
    render_rect(x + 2, y + h - 3, w - 4, 1, 40, 32, 16);
}

void pause_menu_display(MANY_OBJECT *many_ptr)
{
    if (!many_ptr)
    {
        return;
    }

    uint16_t buttons_history[10] = {0};
    uint8_t pause_active = 1;

    char str_level[24];
    char str_hp[24];
    char str_mp[24];
    char str_str[24];
    char str_exp[24];
    char str_next[24];
    char str_gold[24];

    /* Cálculo de estadísticas */
    uint8_t next_level = many_ptr->level + 1;
    int next_exp_val = get_next_exp(next_level) - many_ptr->exp;

    /* Preformatear textos de estadísticas */
    sprintf(str_level, "LEVEL %d", many_ptr->level);
    sprintf(str_hp, "HP    %d/%d", many_ptr->hp, many_ptr->max_hp);
    sprintf(str_mp, "MP    %d/%d", many_ptr->mp, many_ptr->max_mp);

    if (many_ptr->reliq.has_vampire_killer)
    {
        sprintf(str_str, "STR   %d +10", many_ptr->att);
    }
    else
    {
        sprintf(str_str, "STR   %d", many_ptr->att);
    }

    sprintf(str_exp, "EXP   %d", many_ptr->exp);
    sprintf(str_next, "NEXT  %d", next_exp_val);
    sprintf(str_gold, "GOLD  %d", many_ptr->money);

    while (pause_active)
    {
        /* Carga la textura en VRAM cada frame antes de dibujar */
        pause_menu_load_texture();
        uint16_t held_buttons;
        uint16_t pressed_buttons;
        input_read(&held_buttons, &pressed_buttons, buttons_history);

        /* Salir con botón START */
        if (pressed_buttons & PAD_START)
        {
            pause_active = 0;
            break;
        }

        /* 1. Fondo de pantalla general oscuro tipo SOTN */
        render_rect_z(0, 0, SCREEN_XRES, SCREEN_YRES, 10, 12, 28, 100);

        /* 2. Barra de encabezado */
        // pause_menu_draw_frame(12, 10, 296, 26, 20, 24, 48);
        // render_text(112, 18, 0, "PAUSE MENU");

        /* 3. Marco y Sprite del Jugador Many (lado izquierdo) */
        pause_menu_draw_frame(12, 42, 136, 142, 16, 18, 36);
        if (s_texture_loaded)
        {
            render_sprt(many_texture, 48, 58, 64, 64, 0, 192, 128, 128, 128);
        }
        render_text(48, 130, 0, "MANY");
        render_text(48, 148, 0, str_level);

        /* 4. Marco de Estadísticas (lado derecho) */
        pause_menu_draw_frame(154, 42, 154, 142, 20, 24, 48);

        uint8_t coord_y = 52;
        /* 5. Renderizado de las estadísticas del jugador */
        render_text(164, coord_y, 0, str_hp);
        if (many_ptr->max_mp) render_text(164, coord_y+=18, 0, str_mp);
        render_text(164, coord_y+=18, 0, str_str);
        // render_text(164, 106, 0, str_str);

        /* Separador visual entre stats de combate y progresión/economía */
        render_rect(162, 122, 138, 2, 70, 60, 40);

        render_text(164, 130, 0, str_exp);
        render_text(164, 148, 0, str_next);
        render_text(164, 166, 0, str_gold);

        /* 6. Barra inferior con indicación para volver al juego */
        // pause_menu_draw_frame(12, 192, 296, 32, 20, 24, 48);
        // render_text(76, 202, 0, "PRESS START TO RESUME");

        graphic_display();
    }
}
