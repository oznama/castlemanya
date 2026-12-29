#include "npc.h"
#include "oziel.h"
#include "iori.h"
#include "misc.h"
#include "../engine/audio.h"
#include "../engine/game_settings.h"
#include "../graphics/graphic.h"
#include "../helpers/level/level_manager.h"
#include "../ui/event_banner.h"
#include "event_system.h"

uint8_t npc_get_interaction_info(const Enemy *enemy, NpcDialogId *out_dialog_id, NpcPortraitId *out_portrait_id)
{
    if (!enemy || !enemy->active || enemy->conversation_id == NPC_DIALOG_NONE)
    {
        if (out_dialog_id)
            *out_dialog_id = NPC_DIALOG_NONE;
        if (out_portrait_id)
            *out_portrait_id = NPC_PORTRAIT_NONE;
        return 0;
    }

    if (out_dialog_id)
        *out_dialog_id = (NpcDialogId)enemy->conversation_id;
    if (out_portrait_id)
        *out_portrait_id = (NpcPortraitId)enemy->conversation_portrait_id;

    return 1;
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
    int32_t margin_x = enemy->conversation_range_x > 0 ? enemy->conversation_range_x : NPC_INTERACTION_MARGIN_X;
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
        if (!enemy->active)
            continue;

        NpcDialogId dialog_id = NPC_DIALOG_NONE;
        NpcPortraitId portrait_id = NPC_PORTRAIT_NONE;
        if (!npc_get_interaction_info(enemy, &dialog_id, &portrait_id))
            continue;

        if (enemy->type == ENEMY_OZIEL && enemy->id == ENTITY_ID_L1_R3_OZIEL)
        {
            if (!level_manager_progress_has(LEVEL_PROGRESS_OZIEL_DIALOG_01_READ))
                dialog_id = NPC_DIALOG_OZIEL_01;
            else if (!level_manager_progress_has(LEVEL_PROGRESS_OZIEL_DIALOG_03_READ))
                dialog_id = many_ptr->money >= 500 ? NPC_DIALOG_OZIEL_03 : NPC_DIALOG_OZIEL_02;
            else if (level_manager_progress_has(LEVEL_PROGRESS_IORI_HIDEOUT_DOOR))
                dialog_id = NPC_DIALOG_OZIEL_05;
            else
                dialog_id = NPC_DIALOG_OZIEL_04;

            if (dialog_id == NPC_DIALOG_NONE)
                continue;
        }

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
    misc_render_icon(prompt_x + 3, prompt_y + 2, 112, 144, 10, 10);
}

/* Diálogos estáticos y acotados para NPCs */
static const ConversationLine s_oziel_dialog_01_polite_lines[] = {
    {"OZIEL", NPC_PORTRAIT_OZIEL, "Hola, Many!"},
    {"MANY", NPC_PORTRAIT_MANY, "Oziel, que haces aqui?"},
    {"MANY", NPC_PORTRAIT_MANY, "No puedo entrar!"},
    {"OZIEL", NPC_PORTRAIT_OZIEL, "Entregame 500 pesos y veremos"},
    {"MANY", NPC_PORTRAIT_MANY, "No puede ser!"},
    {"MANY", NPC_PORTRAIT_MANY, "Todo tiene que ser dinero?"},
    {"MANY", NPC_PORTRAIT_MANY, "No traigo dinero!"},
    {"OZIEL", NPC_PORTRAIT_OZIEL, "No hay problema"},
};
static const ConversationLine s_oziel_dialog_01_rude_lines[] = {
    {"OZIEL", NPC_PORTRAIT_OZIEL, "Pedos, Paguer!"},
    {"MANY", NPC_PORTRAIT_MANY, "Oziel, tu que verga haces aqui?"},
    {"MANY", NPC_PORTRAIT_MANY, "No puedo entrar a la puta madre!"},
    {"OZIEL", NPC_PORTRAIT_OZIEL, "Tranquilo, afloja 500 varos y ya vemos"},
    {"MANY", NPC_PORTRAIT_MANY, "No mames!"},
    {"MANY", NPC_PORTRAIT_MANY, "Por que todo tiene que ser dinero?"},
    {"MANY", NPC_PORTRAIT_MANY, "No traego varo!"},
    {"OZIEL", NPC_PORTRAIT_OZIEL, "No hay pedo"},
};
static const ConversationLine s_oziel_dialog_02_polite_lines[] = {
    {"OZIEL", NPC_PORTRAIT_OZIEL, "Dicen que a veces"},
    {"OZIEL", NPC_PORTRAIT_OZIEL, "se esconde dinero en las velas"},
    {"MANY", NPC_PORTRAIT_MANY, "Que curioso!"}
};
static const ConversationLine s_oziel_dialog_02_rude_lines[] = {
    {"OZIEL", NPC_PORTRAIT_OZIEL, "Dicen que, eliiiiaaaas"},
    {"OZIEL", NPC_PORTRAIT_OZIEL, "aveces esconde su dinero en las velas"},
    {"MANY", NPC_PORTRAIT_MANY, "Verga que mamada!"}
};
static const ConversationLine s_oziel_dialog_03_polite_lines[] = {
    {"MANY", NPC_PORTRAIT_MANY, "Aqui esta el dinero"},
    {"MANY", NPC_PORTRAIT_MANY, "Y ahora que?"},
    {"OZIEL", NPC_PORTRAIT_OZIEL, "Gracias, Many"},
    {"OZIEL", NPC_PORTRAIT_OZIEL, "Se 'dice' que para mostrar tu valia Belmont"},
    {"OZIEL", NPC_PORTRAIT_OZIEL, "Debes derrotar al 'loco'"},
    {"OZIEL", NPC_PORTRAIT_OZIEL, "Yo tengo la llave de su madriguera"},
    {"MANY", NPC_PORTRAIT_MANY, "Ya entiendo!"},
};
static const ConversationLine s_oziel_dialog_03_rude_lines[] = {
    {"MANY", NPC_PORTRAIT_MANY, "Aqui esta el puto dinero"},
    {"MANY", NPC_PORTRAIT_MANY, "Y ahora que?"},
    {"OZIEL", NPC_PORTRAIT_OZIEL, "Bendito sea Many"},
    {"OZIEL", NPC_PORTRAIT_OZIEL, "Se 'dice', que para mostrar tu valia Belmont"},
    {"OZIEL", NPC_PORTRAIT_OZIEL, "Debes derrotar al 'loco'"},
    {"OZIEL", NPC_PORTRAIT_OZIEL, "Yo solo tengo la llave de su madriguera"},
    {"MANY", NPC_PORTRAIT_MANY, "MMMMMMMMMMMMM!"},
};
static const ConversationLine s_oziel_dialog_04_polite_lines[] = {
    {"OZIEL", NPC_PORTRAIT_OZIEL, "Averigua donde usarla"},
    {"MANY", NPC_PORTRAIT_MANY, "Oziel, dime donde usarla"},
    {"MANY", NPC_PORTRAIT_MANY, "Por favor, necesito paciencia"},
};
static const ConversationLine s_oziel_dialog_04_rude_lines[] = {
    {"OZIEL", NPC_PORTRAIT_OZIEL, "Averigua donde usarla"},
    {"MANY", NPC_PORTRAIT_MANY, "Verga Oziel, dime donde usarla"},
    {"MANY", NPC_PORTRAIT_MANY, "Por dios, mi paciencia"},
};
static const ConversationLine s_oziel_dialog_05_polite_lines[] = {
    {"OZIEL", NPC_PORTRAIT_OZIEL, "Ve por 'el loco' Many"}
};
static const ConversationLine s_oziel_dialog_05_rude_lines[] = {
    {"OZIEL", NPC_PORTRAIT_OZIEL, "A por 'el loco' paguer"}
};
static const ConversationLine s_iori_dialog_intro_polite_lines[] = {
    {"MANY", NPC_PORTRAIT_MANY, "Iori, que haces aqui?"},
    {"MANY", NPC_PORTRAIT_MANY, "Tu presencia no tiene sentido"},
    {"IORI YAGAMI", NPC_PORTRAIT_IORI, "Sugu raku ni shite yaru", 1, AUIDO_SFX_IORI_INTRO},
    {"MANY", NPC_PORTRAIT_MANY, "Ah, ya entendi!"},
    {"MANY", NPC_PORTRAIT_MANY, "Es venganza por 'el show de Many'"},
    {"IORI YAGAMI", NPC_PORTRAIT_IORI, "Kisama no shi o motte na!"},
    {"MANY", NPC_PORTRAIT_MANY, "Quisiera evitar esto"},
    {"MANY", NPC_PORTRAIT_MANY, "Pero resolvamoslo como caballeros"},
};
static const ConversationLine s_iori_dialog_intro_rude_lines[] = {
    {"MANY", NPC_PORTRAIT_MANY, "Verga Yori no mames, tu que verga quieres aqui?"},
    {"MANY", NPC_PORTRAIT_MANY, "Ni siquiera entras en contexto"},
    {"IORI YAGAMI", NPC_PORTRAIT_IORI, "Sugu raku ni shite yaru", 1, AUIDO_SFX_IORI_INTRO},
    {"MANY", NPC_PORTRAIT_MANY, "Ha ya se!"},
    {"MANY", NPC_PORTRAIT_MANY, "Es venganza por 'el show de Many' vea?"},
    {"IORI YAGAMI", NPC_PORTRAIT_IORI, "Kisama no shi o motte na!"},
    {"MANY", NPC_PORTRAIT_MANY, "Vete a la verga"},
    {"MANY", NPC_PORTRAIT_MANY, "A mi me hablas en espanish"},
};

typedef struct
{
    NpcDialogId id;
    const ConversationLine *polite_lines;
    const ConversationLine *rude_lines;
    uint8_t line_count;
} NpcDialogDefinition;

static const NpcDialogDefinition s_dialog_definitions[] = {
    {NPC_DIALOG_OZIEL_01, s_oziel_dialog_01_polite_lines, s_oziel_dialog_01_rude_lines, 8},
    {NPC_DIALOG_OZIEL_02, s_oziel_dialog_02_polite_lines, s_oziel_dialog_02_rude_lines, 3},
    {NPC_DIALOG_OZIEL_03, s_oziel_dialog_03_polite_lines, s_oziel_dialog_03_rude_lines, 7},
    {NPC_DIALOG_OZIEL_04, s_oziel_dialog_04_polite_lines, s_oziel_dialog_04_rude_lines, 3},
    {NPC_DIALOG_OZIEL_05, s_oziel_dialog_05_polite_lines, s_oziel_dialog_05_rude_lines, 1},
    {NPC_DIALOG_IORI_INTRO, s_iori_dialog_intro_polite_lines, s_iori_dialog_intro_rude_lines, 8}
};

static const NpcDialogDefinition *npc_find_dialog(NpcDialogId dialog_id)
{
    for (uint8_t i = 0;
         i < sizeof(s_dialog_definitions) / sizeof(s_dialog_definitions[0]);
         i++)
    {
        if (s_dialog_definitions[i].id == dialog_id)
            return &s_dialog_definitions[i];
    }

    return NULL;
}

uint8_t npc_start_conversation(const NpcInteractTarget *target)
{
    if (!target || !target->enemy)
        return 0;

    const NpcDialogDefinition *dialog = npc_find_dialog(target->dialog_id);
    if (!dialog)
        return 0;

    const ConversationLine *lines =
        game_settings_get_language() == GAME_LANGUAGE_POLITE
            ? dialog->polite_lines
            : dialog->rude_lines;

    if (!event_banner_start_conversation(
            (uint16_t)dialog->id,
            lines,
            dialog->line_count))
    {
        return 0;
    }

    if (dialog->id == NPC_DIALOG_OZIEL_04)
    {
        uint8_t stress =
            game_settings_get_difficulty() == GAME_DIFFICULTY_HARD ? 20u : 5u;
        many_add_stress(many_get_instance(), stress);
    }

    target->enemy->conversation_id = (uint16_t)dialog->id;
    target->enemy->state = target->enemy->conversation_start_state;
    return 1;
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
    if (!enemy || enemy->conversation_id == NPC_DIALOG_NONE)
        return;

    enemy->state = enemy->conversation_end_state;

    if (enemy->type == ENEMY_OZIEL && enemy->id == ENTITY_ID_L1_R3_OZIEL &&
        enemy->conversation_id >= NPC_DIALOG_OZIEL_01 &&
        enemy->conversation_id <= NPC_DIALOG_OZIEL_05)
    {
        if (enemy->conversation_id == NPC_DIALOG_OZIEL_03 &&
            !level_manager_progress_has(LEVEL_PROGRESS_OZIEL_DIALOG_03_READ))
        {
            MANY_OBJECT *many_ptr = many_get_instance();
            if (many_ptr && many_ptr->money >= 500)
                many_ptr->money -= 500;
        }

        GameEventFact fact = game_event_fact_conversation_ack(
            1, 3, enemy->conversation_id);
        event_system_emit(&fact);
    }

    if (!enemy->conversation_repeatable)
        enemy->conversation_id = NPC_DIALOG_NONE;
}
