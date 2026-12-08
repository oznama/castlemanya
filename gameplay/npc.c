#include "npc.h"
#include "oziel.h"
#include "iori.h"
#include "misc.h"
#include "../graphics/graphic.h"
#include "../helpers/level/level_manager.h"
#include "../ui/event_banner.h"

uint8_t npc_is_talkable_type(EnemyType type)
{
    switch (type)
    {
    case ENEMY_OZIEL:
    case ENEMY_IORI:
        return 1;
    default:
        return 0;
    }
}

uint8_t npc_get_interaction_info(const Enemy *enemy, NpcDialogId *out_dialog_id, NpcPortraitId *out_portrait_id)
{
    if (!enemy || !enemy->active)
        return 0;

    switch (enemy->type)
    {
    case ENEMY_OZIEL:
        if (out_dialog_id)
            *out_dialog_id = NPC_DIALOG_OZIEL_INTRO;
        if (out_portrait_id)
            *out_portrait_id = NPC_PORTRAIT_OZIEL;
        return 1;
    case ENEMY_IORI:
        if (enemy->state != IORI_STATE_WAIT_DIALOG)
            return 0;
        if (out_dialog_id)
            *out_dialog_id = NPC_DIALOG_IORI_INTRO;
        if (out_portrait_id)
            *out_portrait_id = NPC_PORTRAIT_IORI;
        return 1;
    default:
        if (out_dialog_id)
            *out_dialog_id = NPC_DIALOG_NONE;
        if (out_portrait_id)
            *out_portrait_id = NPC_PORTRAIT_NONE;
        return 0;
    }
}

uint8_t npc_is_in_interaction_range(const Enemy *enemy, const MANY_OBJECT *many_ptr, int32_t *out_dist_sq)
{
    if (!enemy || !enemy->active || !many_ptr)
        return 0;

    /* Centro del jugador Many en coordenadas de pixeles del mundo */
    int32_t many_cx = (int32_t)many_ptr->x + (MANY_COLLISION_WIDTH / 2);
    int32_t many_cy = (int32_t)(many_ptr->y >> 8) + (MANY_COLLISION_HEIGHT / 2);

    /* Centro y dimensiones del NPC */
    int32_t npc_w = enemy->col_w > 0 ? (int32_t)enemy->col_w : 20;
    int32_t npc_h = enemy->col_h > 0 ? (int32_t)enemy->col_h : 48;
    int32_t npc_cx = enemy->x + (npc_w / 2);
    int32_t npc_cy = enemy->y + (npc_h / 2);

    /* Zona de interaccion rectangular en coordenadas del mundo */
    int32_t zone_left;
    int32_t zone_right;
    int32_t margin_x = enemy->type == ENEMY_IORI ? NPC_INTERACTION_AUTO_MARGIN_X : NPC_INTERACTION_MARGIN_X;
    /* direction: 0 = izquierda, 1 = derecha */
    if (enemy->direction)
    {
        zone_left = enemy->x + npc_w;
        zone_right = zone_left + margin_x;
    }
    else
    {
        zone_left = enemy->x - margin_x;
        zone_right = enemy->x;
    }
    int32_t zone_top = enemy->y - NPC_INTERACTION_MARGIN_Y;
    int32_t zone_bottom = enemy->y + npc_h + NPC_INTERACTION_MARGIN_Y;

    if (many_cx < zone_left || many_cx > zone_right ||
        many_cy < zone_top || many_cy > zone_bottom)
    {
        return 0;
    }

    int32_t dx = many_cx - npc_cx;
    int32_t dy = many_cy - npc_cy;
    int32_t dist_sq = (dx * dx) + (dy * dy);

    if (out_dist_sq)
        *out_dist_sq = dist_sq;

    return 1;
}

uint8_t npc_find_interactable(Enemy *enemies, uint8_t enemy_count, const MANY_OBJECT *many_ptr, NpcInteractTarget *out_target)
{
    if (!enemies || enemy_count == 0 || !many_ptr)
        return 0;

    int32_t best_dist_sq = 0x7FFFFFFF;
    int16_t best_index = -1;
    NpcDialogId best_dialog = NPC_DIALOG_NONE;
    NpcPortraitId best_portrait = NPC_PORTRAIT_NONE;

    for (uint8_t i = 0; i < enemy_count; i++)
    {
        Enemy *enemy = &enemies[i];
        if (!enemy->active || !npc_is_talkable_type(enemy->type))
            continue;

        NpcDialogId dialog_id = NPC_DIALOG_NONE;
        NpcPortraitId portrait_id = NPC_PORTRAIT_NONE;
        if (!npc_get_interaction_info(enemy, &dialog_id, &portrait_id))
            continue;

        int32_t dist_sq = 0;
        if (npc_is_in_interaction_range(enemy, many_ptr, &dist_sq))
        {
            /* Seleccion determinista: el mas cercano; en empate, menor indice */
            if (dist_sq < best_dist_sq)
            {
                best_dist_sq = dist_sq;
                best_index = (int16_t)i;
                best_dialog = dialog_id;
                best_portrait = portrait_id;
            }
        }
    }

    if (best_index >= 0)
    {
        if (out_target)
        {
            out_target->enemy = &enemies[best_index];
            out_target->enemy_index = best_index;
            out_target->dialog_id = best_dialog;
            out_target->portrait_id = best_portrait;
            out_target->distance_sq = best_dist_sq;
        }
        return 1;
    }

    return 0;
}

uint8_t npc_find_interactable_in_current_room(const MANY_OBJECT *many_ptr, NpcInteractTarget *out_target)
{
    if (!many_ptr)
        return 0;

    uint8_t enemy_count = 0;
    Enemy *enemies = level_manager_get_current_enemies(&enemy_count);
    if (!enemies || enemy_count == 0)
        return 0;

    return npc_find_interactable(enemies, enemy_count, many_ptr, out_target);
}

void npc_render_prompt(const NpcInteractTarget *target, int32_t cam_x, int32_t cam_y)
{
    if (!target || !target->enemy || !target->enemy->active)
        return;

    int32_t sx = target->enemy->x - cam_x;
    int32_t sy = target->enemy->y - cam_y;
    int32_t w = target->enemy->col_w > 0 ? (int32_t)target->enemy->col_w : 20;
    int32_t h = target->enemy->col_h > 0 ? (int32_t)target->enemy->col_h : 48;

    /* Culling de pantalla */
    if (sx + w < 0 || sx >= SCREEN_XRES || sy + h < 0 || sy >= SCREEN_YRES)
        return;

    /* Posición de la insignia centrada sobre la cabeza del NPC */
    const int32_t prompt_w = 15;
    const int32_t prompt_h = 13;
    int32_t prompt_x = sx + (w / 2) - (prompt_w / 2);
    int32_t prompt_y = sy - (prompt_h + 3);

    if (prompt_y < 12)
        prompt_y = sy + h + 4;

    if (prompt_x < 8)
        prompt_x = 8;
    if (prompt_x > SCREEN_XRES - prompt_w - 8)
        prompt_x = SCREEN_XRES - prompt_w - 8;

    /* Ícono del botón cruz y texto */
    misc_render_icon(prompt_x + 3, prompt_y + 2, 112, 144, 9, 9);
}

/* Diálogos estáticos y acotados para NPCs */
static const ConversationLine s_oziel_dialog_intro_lines[] = {
    {"OZIEL", NPC_PORTRAIT_OZIEL, "Pedos, Paguer!"},
    {"MANY", NPC_PORTRAIT_MANY, "Verga no puedo entrar!"},
    {"OZIEL", NPC_PORTRAIT_OZIEL, "Tranquilo, afloja 500 varos y ya vemos"},
    {"MANY", NPC_PORTRAIT_MANY, "Verga no mames, no traego varo!"},
    {"OZIEL", NPC_PORTRAIT_OZIEL, "No hay pedo, dicen, que elias"},
    {"OZIEL", NPC_PORTRAIT_OZIEL, "aveces esconde su dinero en las velas"},
    {"MANY", NPC_PORTRAIT_MANY, "Verga que mamada!"}
};
static const ConversationLine s_iori_dialog_intro_lines[] = {
    {"MANY", NPC_PORTRAIT_MANY, "Verga Yori no mames, tu que verga quieres aqui?"},
    {"IORI YAGAMI", NPC_PORTRAIT_IORI, "Sugu raku ni shite yaru"},
    {"MANY", NPC_PORTRAIT_MANY, "Vete a la verga"},
    {"MANY", NPC_PORTRAIT_MANY, "A mi me hablas en espanish"},
    {"IORI YAGAMI", NPC_PORTRAIT_IORI, "Kisama no shi o motte na!"},
    {"MANY", NPC_PORTRAIT_MANY, "LA VERGAAAA!"}
};

#define OZIEL_INTRO_LINES_COUNT \
    (sizeof(s_oziel_dialog_intro_lines) / sizeof(s_oziel_dialog_intro_lines[0]))
#define IORI_INTRO_LINES_COUNT \
    (sizeof(s_iori_dialog_intro_lines) / sizeof(s_iori_dialog_intro_lines[0]))

uint8_t npc_start_conversation(const NpcInteractTarget *target)
{
    if (!target || !target->enemy)
        return 0;

    switch (target->enemy->type)
    {
    case ENEMY_OZIEL:
        if (!event_banner_start_conversation(
                (uint16_t)target->dialog_id,
                s_oziel_dialog_intro_lines,
                (uint8_t)OZIEL_INTRO_LINES_COUNT))
        {
            return 0;
        }

        target->enemy->state = OZIEL_STATE_TALK;
        return 1;

    case ENEMY_IORI:
        if (target->dialog_id != NPC_DIALOG_IORI_INTRO ||
            !event_banner_start_conversation(
                (uint16_t)target->dialog_id,
                s_iori_dialog_intro_lines,
                (uint8_t)IORI_INTRO_LINES_COUNT))
        {
            return 0;
        }

        target->enemy->state = IORI_STATE_WAIT_DIALOG;
        return 1;

    default:
        return 0;
    }
}

void npc_render_portrait(uint8_t portrait_id, int32_t x, int32_t y)
{
    switch (portrait_id)
    {
    case NPC_PORTRAIT_MANY:
        many_render_face(x, y);
        break;
    case NPC_PORTRAIT_OZIEL:
        oziel_render_face(x, y);
        break;
    case NPC_PORTRAIT_IORI:
        iori_render_face(x, y);
        break;
    default:
        break;
    }
}

void npc_end_conversation(Enemy *enemy)
{
    if (!enemy)
        return;

    switch (enemy->type)
    {
    case ENEMY_OZIEL:
        enemy->state = OZIEL_STATE_IDLE;
        break;

    case ENEMY_IORI:
        enemy->state = IORI_STATE_THINKING;
        break;

    default:
        break;
    }
}
