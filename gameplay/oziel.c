#include "oziel.h"

#include "../engine/cd_loader.h"
#include "../graphics/graphic.h"

static CD_TEXTURE s_tim_oziel;
static CD_TEXTURE s_tim_oziel_face;

void oziel_init(void)
{
    cd_load_image("\\ASSETS\\OZSPRT.TIM", &s_tim_oziel);
    cd_load_image("\\ASSETS\\OZFACE.TIM", &s_tim_oziel_face);
}

void oziel_render(int32_t cam_x, int32_t cam_y)
{
    render_sprt_z(s_tim_oziel, cam_x, cam_y, 20, 64, 0, 0, 128, 128, 128, 2);
}

void oziel_render_face(int32_t cam_x, int32_t cam_y)
{
    render_sprt_z(s_tim_oziel_face, cam_x, cam_y, 64, 64, 0, 192, 128, 128, 128, 2);
}