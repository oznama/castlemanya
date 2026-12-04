#include "frame.h"
#include "../graphics/graphic.h"

void ui_frame_draw(int x, int y, int w, int h, int r_bg, int g_bg, int b_bg)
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