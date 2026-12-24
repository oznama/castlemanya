#include <stdio.h>
#include <string.h>
#include <psxgpu.h>
#include <psxpad.h>

#include "many.h"
#include "../engine/game_settings.h"
#include "../engine/audio.h"
#include "../engine/cd_loader.h"
#include "../graphics/graphic.h"
#include "../helpers/level/level_generator.h"
#include "../ui/event_banner.h"

extern const uint32_t many_tim[];
static CD_TEXTURE s_many_face_texture;
static uint8_t s_many_face_loaded = 0;

uint8_t many_load_face(void)
{
    TIM_IMAGE tim;
    RECT rect;

    s_many_face_loaded = 0;

    if (GetTimInfo(many_tim, &tim) != 0)
        return 0;

    rect = *tim.prect;
    LoadImage(&rect, tim.paddr);
    DrawSync(0);

    if (tim.mode & 0x8)
    {
        rect = *tim.crect;
        LoadImage(&rect, tim.caddr);
        DrawSync(0);
    }

    s_many_face_texture.mode = tim.mode;
    s_many_face_texture.image_x = tim.prect->x;
    s_many_face_texture.image_y = tim.prect->y;
    s_many_face_texture.image_width =
        (uint16_t)(tim.prect->w *
                   cd_texture_pixels_per_vram_word(&s_many_face_texture));
    s_many_face_texture.image_height = tim.prect->h;
    s_many_face_texture.clut_x = (tim.mode & 0x8) ? tim.crect->x : 0;
    s_many_face_texture.clut_y = (tim.mode & 0x8) ? tim.crect->y : 0;
    s_many_face_loaded = 1;

    return 1;
}

void many_render_face(int32_t x, int32_t y)
{
    if (!s_many_face_loaded)
        return;

    render_sprt_z(
        s_many_face_texture,
        x, y,
        64, 64,
        0, 192,
        128, 128, 128,
        0);
}

#define MOVE_SPEED 2
#define RECOVERY_TIMER 6
#define FIXED_SHIFT 8
#define FIXED_ONE (1 << FIXED_SHIFT)
#define JUMP_SPEED (9 * FIXED_ONE)
#define GRAVITY (FIXED_ONE / 2)
#define MANY_SIZE MANY_COLLISION_HEIGHT
#define BACKDASH_DISTANCE (2 * MANY_COLLISION_WIDTH)
#define HIGHJUMP_SPEED ((196 * FIXED_ONE) / 10)
#define HIGHJUMP_INPUT_WINDOW 20
#define HURT_KNOCKBACK_FRAMES 16
#define WHIP_SPRITE_U 0
#define WHIP_BASE_SPRITE_V 192
#define WHIP_VAMPIRE_KILLER_SPRITE_V 199
#define WHIP_SPRITE_HEIGHT 6
#define WHIP_HIT_EFFECT_U 0
#define WHIP_HIT_EFFECT_V 224
#define WHIP_HIT_EFFECT_SPRITE_SIZE 16
#define WHIP_HIT_EFFECT_QUADRANT_SIZE WHIP_HIT_EFFECT_SPRITE_SIZE
/* Ventana de buffer de entrada para el ataque: si se pulsa atacar durante una
 * recuperación corta (aterrizaje, fin de ataque, etc.) el ataque se ejecuta al
 * recuperar el control en lugar de perderse. */
#define ATTACK_BUFFER_FRAMES 8
#define MANY_STRESS_STEP_FRAMES 300

/* Valores iniciales de una partida nueva */
#define MANY_INITIAL_MAX_HP 70
#define MANY_INITIAL_MAX_MP 0
#define MANY_INITIAL_LEVEL 1
#define MANY_INITIAL_ATT 1
#define MANY_INITIAL_DEF 1
#define MANY_INITIAL_X 10
#define MANY_INITIAL_Y (SCREEN_YRES - MANY_SIZE - FLOOR_LIMIT)

#define MANY_DIED_LOOP_FIRST_FRAME 4
#define MANY_DIED_LOOP_ANIM_SPEED 24
#define DEATH_KNOCKBACK_SPEED 128
#define DEATH_INERTIAL_UP 48
#define DEATH_FALL_SPEED (FIXED_ONE / 8)
#define DEATH_FALL_STOP_GAP (8 * FIXED_ONE)
#define DEATH_ANIMATION_TIME 240

static int32_t drop_through_row = -1;
static int32_t backdash_remaining;
static int8_t backdash_direction;
static uint8_t highjump_input_timer;
static uint8_t landing_timer;
static uint8_t hurt_timer;
static uint8_t invulnerable_timer;
static uint8_t attack_buffer_timer;
static uint8_t controls_locked;

/* Marca por ataque para no repetir el SFX del latigo mientras la ventana activa
 * permanece abierta; se reinicia al salir del estado de ataque. */
static uint8_t lash_sfx_played;

static int32_t y_velocity;
static int32_t x_velocity;

/* Estado de la secuencia de muerte (declarado aqui para que many_reset_spawn pueda limpiarlo) */
static int32_t death_x_velocity;
static int32_t death_lift_remaining;
static int8_t death_many_up;
static int32_t death_fall_limit_y;
static uint16_t death_timer;
static uint16_t stress_timer;

MANY_OBJECT many = {
    .current_state = MANY_STATE_IDLE, // Estado base respirando
    .x = MANY_INITIAL_X,              // Posicion inicial en X
    .y = MANY_INITIAL_Y * FIXED_ONE,  // Posicion inicial en Y (ver many_init)
    .direction = 1,                   // Direccion derecha
    .grouded = 1,                     // En el piso
    .can_double_jump = 0,
    .r = 128, // Color R
    .g = 128, // Color G
    .b = 128, // Color B
    .anim = {
        [MANY_STATE_IDLE] = {.w = 32, .h = 64, .u = 0, .v = 0, .current_frame = 0, .total_frames = 4, .anim_timer = 0, .anim_speed = 16, .anim_dir = 1},
        [MANY_STATE_RUN] = {.w = 48, .h = 48, .u = 0, .v = 0, .current_frame = 0, .total_frames = 3, .anim_timer = 0, .anim_speed = 16, .anim_dir = 1},
        [MANY_STATE_ATTACK] = {.w = 64, .h = 64, .u = 0, .v = 0, .current_frame = 0, .total_frames = 5, .anim_timer = 0, .anim_speed = 8, .anim_dir = 1},
        [MANY_STATE_ATTACK_CROUNCH] = {.w = 64, .h = 64, .u = 0, .v = 64, .current_frame = 0, .total_frames = 5, .anim_timer = 0, .anim_speed = 8, .anim_dir = 1},
        [MANY_STATE_JUMP] = {.w = 32, .h = 64, .u = 0, .v = 64, .current_frame = 0, .total_frames = 1, .anim_timer = 0, .anim_speed = 1, .anim_dir = 1},
        [MANY_STATE_FALL] = {.w = 32, .h = 64, .u = 32, .v = 64, .current_frame = 0, .total_frames = 1, .anim_timer = 0, .anim_speed = 1, .anim_dir = 1},
        [MANY_STATE_CROUNCH] = {.w = 32, .h = 64, .u = 64, .v = 64, .current_frame = 0, .total_frames = 1, .anim_timer = 0, .anim_speed = 1, .anim_dir = 1},
        [MANY_STATE_HURT] = {.w = 32, .h = 64, .u = 96, .v = 64, .current_frame = 0, .total_frames = 1, .anim_timer = 0, .anim_speed = 16, .anim_dir = 1},
        [MANY_STATE_BACKDASH] = {.w = 32, .h = 64, .u = 0, .v = 128, .current_frame = 0, .total_frames = 1, .anim_timer = 0, .anim_speed = 1, .anim_dir = 1},
        [MANY_STATE_HIGHJUMP] = {.w = 32, .h = 64, .u = 32, .v = 128, .current_frame = 0, .total_frames = 1, .anim_timer = 0, .anim_speed = 1, .anim_dir = 1},
        [MANY_STATE_DIED] = {.w = 64, .h = 64, .u = 0, .v = 0, .current_frame = 0, .total_frames = 10, .anim_timer = 0, .anim_speed = 8, .anim_dir = 1}
    }
};

void many_change_state(ManyState new_state);
uint8_t many_is_state_locked(void);
void many_action_attack(uint16_t held_buttons, uint16_t pressed_buttons, uint16_t buttons_history[10]);
void many_move_crouch(uint16_t held_buttons);

CD_TEXTURE many_base_tim;
CD_TEXTURE many_action_tim;
CD_TEXTURE many_attack_tim;
CD_TEXTURE many_die_tim;
CD_TEXTURE many_weapons_tim;

static CD_TEXTURE *many_texture_for_state(ManyState state)
{
    switch (state)
    {
    case MANY_STATE_RUN:
        return &many_action_tim;
    case MANY_STATE_ATTACK:
    case MANY_STATE_ATTACK_CROUNCH:
        return &many_attack_tim;
    case MANY_STATE_DIED:
        return &many_die_tim;
    default:
        return &many_base_tim;
    }
}

static void many_draw_sprite(int32_t x, int32_t y)
{
    /* Efecto de parpadeo (i-frames) tras recibir daño */
    if (invulnerable_timer > 0 && (invulnerable_timer & 2))
    {
        return;
    }

    SPRITE_OBJECT *anim = &many.anim[many.current_state];
    int32_t draw_x = x + (MANY_COLLISION_WIDTH - (int32_t)anim->w) / 2;
    int32_t draw_y = y + (MANY_COLLISION_HEIGHT - (int32_t)anim->h);
    uint8_t u = (uint8_t)(anim->u + anim->current_frame * anim->w);
    uint8_t v = (uint8_t)anim->v;

    if (many.current_state == MANY_STATE_DIED)
    {
        u = (uint8_t)(anim->u + (anim->current_frame % 4) * anim->w);
        v = (uint8_t)(anim->v + (anim->current_frame / 4) * anim->h);
    }

    render_poly_ft4_z(*many_texture_for_state(many.current_state),
                    draw_x, draw_y,
                    anim->w, anim->h,
                    u, v,
                    many.r, many.g, many.b,
                    !many.direction, 0, Z_MANY);
}

/* Calcula la geometria activa del latigo a partir de la posicion base de Many
 * (esquina superior izquierda de su caja de colision, en el espacio que use el
 * llamador). Se comparte entre render y hitbox para no duplicar la formula. */
static uint8_t many_whip_active_rect(
    int32_t base_x,
    int32_t base_y,
    int8_t *out_facing,
    int32_t *out_x,
    int32_t *out_y,
    int32_t *out_w,
    int32_t *out_h)
{
    if (many.current_state != MANY_STATE_ATTACK &&
        many.current_state != MANY_STATE_ATTACK_CROUNCH)
        return 0;

    if (many.anim[many.current_state].current_frame < 2)
        return 0;

    int8_t facing = many.direction ? 1 : -1;
    int8_t vk = many.reliq.has_vampire_killer;
    int32_t origin_x = base_x + MANY_COLLISION_WIDTH + facing * 8;
    int32_t segment_x = facing > 0 ? origin_x + 16 : origin_x - (vk ? 93 : 78);
    int32_t segment_w = vk ? 65 : 49;
    int32_t segment_y = many.current_state == MANY_STATE_ATTACK ? base_y + WHIP_SPRITE_HEIGHT - ( vk ? 2 : 0) : base_y + ( vk ? 16 : 18);

    if (out_facing) *out_facing = facing;
    if (out_x) *out_x = segment_x;
    if (out_y) *out_y = segment_y;
    if (out_w) *out_w = segment_w;
    if (out_h) *out_h = WHIP_SPRITE_HEIGHT + ( vk ? 4 : 0);

    return 1;
}

static void many_draw_whip(int32_t x, int32_t y)
{
    int32_t segment_x = 0;
    int32_t segment_y = 0;
    int32_t segment_w = 0;
    int32_t segment_h = 0;

    if (!many_whip_active_rect(x, y, NULL, &segment_x, &segment_y, &segment_w, &segment_h))
        return;

    int8_t vk = many.reliq.has_vampire_killer;
    uint8_t v = vk ? WHIP_VAMPIRE_KILLER_SPRITE_V : WHIP_BASE_SPRITE_V;

    render_poly_ft4_z(
        many_weapons_tim,
        segment_x, segment_y,
        segment_w, segment_h,
        WHIP_SPRITE_U, v,
        128, 128, 128,
        !many.direction, 0, Z_WHIP);
}

void many_render_whip_hit_effect(int32_t x, int32_t y, uint8_t frame)
{
    uint8_t sprite_frames[4] = { 0, 1, 2, 3 };
    uint32_t random_state =
        (uint32_t)x * 1103515245u +
        (uint32_t)y * 12345u +
        (uint32_t)(frame + 1u) * 0x9e3779b9u;

    for (int8_t i = 3; i > 0; i--)
    {
        random_state = random_state * 1664525u + 1013904223u;
        uint8_t swap_index = (uint8_t)(
            ((random_state >> 16) * (uint32_t)(i + 1)) >> 16);
        uint8_t sprite_frame = sprite_frames[i];
        sprite_frames[i] = sprite_frames[swap_index];
        sprite_frames[swap_index] = sprite_frame;
    }

    for (uint8_t quadrant = 0; quadrant < 4; quadrant++)
    {
        uint8_t quadrant_x = quadrant & 1u;
        uint8_t quadrant_y = (quadrant >> 1) & 1u;

        render_poly_ft4_z(
            many_weapons_tim,
            x + (int32_t)quadrant_x * WHIP_HIT_EFFECT_QUADRANT_SIZE,
            y + (int32_t)quadrant_y * WHIP_HIT_EFFECT_QUADRANT_SIZE,
            WHIP_HIT_EFFECT_QUADRANT_SIZE, WHIP_HIT_EFFECT_QUADRANT_SIZE,
            (uint8_t)(WHIP_HIT_EFFECT_U +
                      sprite_frames[quadrant] * WHIP_HIT_EFFECT_SPRITE_SIZE),
            WHIP_HIT_EFFECT_V,
            128, 128, 128,
            quadrant_x, quadrant_y, Z_WHIP);
    }
}

void many_reset_spawn(void);

void many_reset_new_game(void)
{
    many.max_hp = MANY_INITIAL_MAX_HP;
    many.hp = many.max_hp;
    many.max_mp = MANY_INITIAL_MAX_MP;
    many.mp = many.max_mp;
    many.max_stress = MANY_MAX_STRESS;
    many.stress = 0;
    stress_timer = 0;
    many.level = MANY_INITIAL_LEVEL;
    many.att = MANY_INITIAL_ATT;
    many.def = MANY_INITIAL_DEF;
    many.money = 0;
    many.exp = 0;
    memset(&many.reliq, 0, sizeof(many.reliq));
    many_reset_spawn();
}

void many_load_assets(void)
{
    cd_load_image("\\ASSETS\\IMG\\MANY\\MANYBAS.TIM", &many_base_tim);
    cd_load_image("\\ASSETS\\IMG\\MANY\\MANYACT.TIM", &many_action_tim);
    cd_load_image("\\ASSETS\\IMG\\MANY\\MANYATK.TIM", &many_attack_tim);
    cd_load_image("\\ASSETS\\IMG\\MANY\\MANYDIE.TIM", &many_die_tim);
    cd_load_image("\\ASSETS\\IMG\\MANY\\MANYWEAP.TIM", &many_weapons_tim);
}

void many_change_state(ManyState new_state)
{
    if (many.current_state == new_state)
    {
        return;
    }

    many.current_state = new_state;

    // Reiniciar los valores de la animación que va a comenzar
    many.anim[new_state].current_frame = 0;
    many.anim[new_state].anim_timer = 0;
    many.anim[new_state].anim_dir = 1;
}

void many_set_controls_locked(uint8_t locked)
{
    uint8_t new_lock = locked != 0;

    if (controls_locked == new_lock)
        return;

    controls_locked = new_lock;
    attack_buffer_timer = 0;

    if (controls_locked)
    {
        x_velocity = 0;
        backdash_remaining = 0;
        many_change_state(MANY_STATE_IDLE);
    }
}

/* Cambia de estado conservando el fotograma y el timer de la animación actual.
 * Se usa para encadenar animaciones equivalentes (ej. ataque aéreo -> ataque
 * agachado al aterrizar) sin que el ataque se reinicie o se cancele. */
static void many_change_state_keep_anim(ManyState new_state)
{
    if (many.current_state == new_state)
    {
        return;
    }

    many.anim[new_state].current_frame = many.anim[many.current_state].current_frame;
    many.anim[new_state].anim_timer = many.anim[many.current_state].anim_timer;
    many.anim[new_state].anim_dir = many.anim[many.current_state].anim_dir;
    many.current_state = new_state;
}

uint8_t many_is_state_locked(void)
{
    if (controls_locked ||
        landing_timer > 0 ||
        many.current_state == MANY_STATE_ATTACK ||
        many.current_state == MANY_STATE_ATTACK_CROUNCH ||
        many.current_state == MANY_STATE_HURT ||
        many.current_state == MANY_STATE_BACKDASH ||
        many.current_state == MANY_STATE_DIED
    )
    {
        return 1;
    }
    return 0;
}

void many_action_attack(uint16_t held_buttons, uint16_t pressed_buttons, uint16_t buttons_history[10])
{
    /*
    const PadButton PAD_BACK = many.direction ? PAD_LEFT : PAD_RIGHT;
    const PadButton PAD_FORWARD = many.direction ? PAD_RIGHT : PAD_LEFT;
    if (
        (buttons_history[2] & PAD_DOWN) &&
        (buttons_history[1] & PAD_FORWARD) &&
        (pressed_buttons & PAD_SQUARE)
    )
        // TODO JADOOOOUKEEEEN!
    else if (
        (buttons_history[3] & PAD_BACK) &&
        (buttons_history[2] & PAD_UP) &&
        (buttons_history[1] & PAD_FORWARD) &&
        (pressed_buttons & PAD_SQUARE)
    )
        // TODO DARK SOU STILL DAIK SOUL DAY MEDAMORFOSIS!;
        // TODO Poder carta del tarok
    else*/
    (void)buttons_history;

    if (pressed_buttons & PAD_SQUARE)
    {
        /* Ataque en el aire: siempre de pie. En suelo, con ABAJO mantenido o
         * desde agachado, usa el ataque agachado. */
        if (many.grouded &&
            ((held_buttons & PAD_DOWN) || many.current_state == MANY_STATE_CROUNCH))
            many_change_state(MANY_STATE_ATTACK_CROUNCH);
        else
            many_change_state(MANY_STATE_ATTACK);
    }
}

void many_move_crouch(uint16_t held_buttons)
{
    if (!many.grouded)
        return;

    if (held_buttons & PAD_DOWN)
    {
        many_change_state(MANY_STATE_CROUNCH);
    }
    else if (many.current_state == MANY_STATE_CROUNCH)
    {
        if (held_buttons & (PAD_LEFT | PAD_RIGHT))
            many_change_state(MANY_STATE_RUN);
        else
            many_change_state(MANY_STATE_IDLE);
    }
}

// Para detectar si los pies de many estan sobre una plataforma
static int32_t many_oneway_support_row(
    const DynamicLevel *level,
    int32_t x,
    int32_t y)
{
    int32_t feet_y = y + MANY_COLLISION_HEIGHT;

    if ((feet_y & (TILE_SIZE - 1)) != 0)
        return -1;

    int32_t ty = feet_y >> 4;
    int32_t start_tx = x >> 4;
    int32_t end_tx = (x + MANY_COLLISION_WIDTH - 1) >> 4;

    for (int32_t tx = start_tx; tx <= end_tx; tx++)
    {
        if (level_get_tile_collision(level, tx, ty) == TILE_COLL_ONEWAY)
            return ty;
    }

    return -1;
}

MANY_OBJECT *many_get_instance(void)
{
    return &many;
}

void many_set_position(int32_t world_x, int32_t world_y)
{
    many.x = world_x;
    many.y = world_y * FIXED_ONE;

    x_velocity = 0;
    y_velocity = 0;
    drop_through_row = -1;
    backdash_remaining = 0;
    landing_timer = 0;
    many.grouded = 1;
}

void many_reset_spawn(void)
{
    /* Restablece todo el estado transitorio para que Many no reaparezca muerto,
     * herido, en i-frames, en medio de un ataque o con velocidades pendientes. */
    many.x = MANY_INITIAL_X;
    many.y = MANY_INITIAL_Y * FIXED_ONE;
    many.direction = 1;
    many.grouded = 1;
    many.can_double_jump = 0;
    many.current_state = MANY_STATE_IDLE;
    many.anim[MANY_STATE_IDLE].current_frame = 0;
    many.anim[MANY_STATE_IDLE].anim_timer = 0;
    many.anim[MANY_STATE_IDLE].anim_dir = 1;

    x_velocity = 0;
    y_velocity = 0;
    drop_through_row = -1;
    backdash_remaining = 0;
    backdash_direction = 0;
    highjump_input_timer = 0;
    landing_timer = 0;
    hurt_timer = 0;
    invulnerable_timer = 0;
    attack_buffer_timer = 0;
    controls_locked = 0;
    lash_sfx_played = 0;
    death_x_velocity = 0;
    death_lift_remaining = 0;
    death_many_up = 0;
    death_fall_limit_y = 0;
    death_timer = 0;
    stress_timer = 0;
}

void many_render_in_camera(int32_t cam_x, int32_t cam_y)
{
    int32_t screen_x = (int32_t)many.x - cam_x;
    int32_t screen_y = (int32_t)(many.y >> FIXED_SHIFT) - cam_y;

    many_draw_whip(screen_x, screen_y);
    many_draw_sprite(screen_x, screen_y);
}

void many_update_idle_animation(void)
{
    if (many.current_state != MANY_STATE_IDLE)
        return;

    (void)update_animation(&many.anim[MANY_STATE_IDLE]);
}

GameState many_update_in_level(uint16_t held_buttons, uint16_t pressed_buttons, uint16_t buttons_history[10], void *dynamic_level_ptr)
{

    if (many.current_state == MANY_STATE_DIED)
    {
        SPRITE_OBJECT *anim = &many.anim[MANY_STATE_DIED];
        uint8_t frame_speed = anim->current_frame >= MANY_DIED_LOOP_FIRST_FRAME
                              ? MANY_DIED_LOOP_ANIM_SPEED
                              : anim->anim_speed;
        anim->anim_timer++;
        if (anim->anim_timer >= frame_speed)
        {
            anim->anim_timer = 0;

            if (anim->current_frame >= anim->total_frames - 1)
                anim->current_frame = MANY_DIED_LOOP_FIRST_FRAME;
            else
                anim->current_frame++;
        }

        int32_t requested_vy = death_many_up
            ? -1
            : 0;
        int32_t current_x = (int32_t)many.x;
        int32_t current_y = (int32_t)(many.y >> FIXED_SHIFT);
        int32_t previous_y = current_y;
        int32_t vx = death_x_velocity > 0
                         ? (many.direction == 0 ? 1 : -1)
                         : 0;
        int32_t vy = requested_vy;
        bool is_grounded = false;

        DynamicLevel *level = (DynamicLevel *)dynamic_level_ptr;
        if (level)
        {
            level_resolve_entity_collision(
                level,
                &current_x, &current_y,
                &vx, &vy,
                MANY_COLLISION_WIDTH,
                MANY_COLLISION_HEIGHT,
                -1,
                &is_grounded);
        }
        else
        {
            current_x += vx;
            current_y += vy;
        }

        many.x = (uint32_t)current_x;

        if (death_x_velocity > 0)
        {
            if (vx == 0)
                death_x_velocity = 0;
            else
                death_x_velocity--;
        }

        /* Cuenta el ascenso realmente realizado, respetando la colisión con techos. */
        if (death_many_up)
        {
            int32_t climbed = previous_y - current_y;
            if (climbed > 0) death_lift_remaining -= climbed;

            if (death_lift_remaining <= 0 || (requested_vy < 0 && vy == 0))
            {
                death_lift_remaining = 0;
                death_many_up = 0;
                y_velocity = 0;
            }
            many.y = (uint32_t)(current_y * FIXED_ONE);
        }
        else
        {
            int32_t new_y = (int32_t)many.y + DEATH_FALL_SPEED;
            if (new_y > death_fall_limit_y)
                new_y = death_fall_limit_y;

            many.y = (uint32_t)new_y;
            many.grouded = 0;
            y_velocity = 0;

            ++death_timer;
            if (death_timer < DEATH_ANIMATION_TIME)
            {
                uint8_t fade_level = (uint8_t)(
                    (death_timer * GRAPHIC_FADE_STEPS + DEATH_ANIMATION_TIME - 1) /
                    DEATH_ANIMATION_TIME);

                graphic_fade_overlay(fade_level);
            }
            else
            {
                graphic_fade_overlay(GRAPHIC_FADE_BLACK);
            }
        }

        return death_timer == DEATH_ANIMATION_TIME ? GAME_STATE_GAMEOVER : GAME_STATE_GAME;
    }

    DynamicLevel *level = (DynamicLevel *)dynamic_level_ptr;
    if (!level)
        return GAME_STATE_GAME;

    if (++stress_timer >= MANY_STRESS_STEP_FRAMES)
    {
        stress_timer = 0;
        if (many.stress < many.max_stress)
        {
            many.stress++;
        }
        else if (many.hp > 1)
        {
            many.hp--;
        }
        else
        {
            many.hp = 0;
            death_x_velocity = 0;
            death_lift_remaining = DEATH_INERTIAL_UP;
            death_many_up = 1;
            death_fall_limit_y = many.y > DEATH_FALL_STOP_GAP
                                 ? (int32_t)(many.y - DEATH_FALL_STOP_GAP)
                                 : 0;
            many.grouded = 0;
            many_change_state(MANY_STATE_DIED);
            return GAME_STATE_GAME;
        }
    }

    uint8_t was_grounded = many.grouded;
    uint8_t drop_through_requested = 0;

    // Accion para que many pueda bajar plataformas
    if (!many_is_state_locked() &&
        many.grouded &&
        (held_buttons & PAD_DOWN) &&
        (pressed_buttons & PAD_CROSS))
    {
        int32_t player_y = (int32_t)(many.y >> FIXED_SHIFT);
        int32_t row = many_oneway_support_row(
            level,
            (int32_t)many.x,
            player_y);

        if (row >= 0)
        {
            drop_through_row = row;
            drop_through_requested = 1;
            many.grouded = 0;
            y_velocity = 0;
        }
    }

    // 1. Acciones de ataque y agacharse si no esta bloqueado
    uint8_t highjump_requested = 0;

    /* Registrar la pulsacion de ataque en un buffer corto para no perderla
     * durante recuperaciones breves (aterrizaje, cola de ataque, etc.). */
    if (pressed_buttons & PAD_SQUARE)
        attack_buffer_timer = ATTACK_BUFFER_FRAMES;
    else if (attack_buffer_timer > 0)
        attack_buffer_timer--;

    if (!many_is_state_locked())
    {
        highjump_requested = many.reliq.has_high_jump && highjump_input_timer > 0 && (held_buttons & PAD_UP) && (pressed_buttons & PAD_CROSS) && many.grouded;

        if (highjump_requested || (pressed_buttons & PAD_CROSS))
        {
            highjump_input_timer = 0;
        }
        else if (pressed_buttons & PAD_DOWN)
        {
            highjump_input_timer = HIGHJUMP_INPUT_WINDOW;
        }
        else if (highjump_input_timer > 0)
        {
            highjump_input_timer--;
        }

        if (attack_buffer_timer > 0)
        {
            attack_buffer_timer = 0;
            many_action_attack(held_buttons, PAD_SQUARE, buttons_history);
        }
        else
        {
            many_action_attack(held_buttons, 0, buttons_history);
        }

        if (!many_is_state_locked())
        {
            many_move_crouch(held_buttons);
        }

        if (!many_is_state_locked() &&
            many.current_state != MANY_STATE_CROUNCH &&
            many.grouded &&
            !highjump_requested &&
            backdash_remaining == 0 &&
            (pressed_buttons & PAD_TRIANGLE))
        {
            backdash_direction = many.direction ? -1 : 1;
            backdash_remaining = BACKDASH_DISTANCE;
            many_change_state(MANY_STATE_BACKDASH);
            audio_play_sfx(AUDIO_SFX_BACKSLASH, SPEED_1X);
        }
    }
    else
    {
        highjump_input_timer = 0;
    }

    // 2. Movimiento horizontal
    int32_t vx = 0;

    if (many.current_state == MANY_STATE_CROUNCH)
    {
        x_velocity = 0;
    }
    else if (many.current_state == MANY_STATE_HURT)
    {
        /* En estado de daño se mantiene la inercia del knockback */
        vx = x_velocity;
    }
    else if (backdash_remaining > 0)
    {
        int32_t dash_step = backdash_remaining < RECOVERY_TIMER
                                ? backdash_remaining
                                : RECOVERY_TIMER;

        vx = backdash_direction * dash_step;
    }
    else if (!many_is_state_locked())
    {
        if (held_buttons & PAD_LEFT)
        {
            vx = -MOVE_SPEED;
            many.direction = 0;
            if (many.grouded)
                many_change_state(MANY_STATE_RUN);
        }
        else if (held_buttons & PAD_RIGHT)
        {
            vx = MOVE_SPEED;
            many.direction = 1;
            if (many.grouded)
                many_change_state(MANY_STATE_RUN);
        }
        else if (many.grouded && many.current_state != MANY_STATE_ATTACK)
        {
            many_change_state(MANY_STATE_IDLE);
        }
    }

    // 3. Salto
    if (!many_is_state_locked() && !drop_through_requested && backdash_remaining == 0 && (pressed_buttons & PAD_CROSS))
    {
        if (highjump_requested)
        {
            y_velocity = -HIGHJUMP_SPEED;
            many.grouded = 0;
            many.can_double_jump = many.reliq.has_double_jump;
            many_change_state(MANY_STATE_HIGHJUMP);
            x_velocity = vx;
        }
        else if (many.grouded)
        {
            y_velocity = -JUMP_SPEED;
            many.grouded = 0;
            many.can_double_jump = many.reliq.has_double_jump;
            many_change_state(MANY_STATE_JUMP);
            x_velocity = vx;
        }
        else if (many.can_double_jump)
        {
            y_velocity = -JUMP_SPEED;
            many.can_double_jump = 0;
            many_change_state(MANY_STATE_JUMP);
            if (vx != 0)
                x_velocity = vx;
        }
    }

    // Si esta en el aire, aplicar inercia horizontal y gravedad
    if (!many.grouded)
    {
        if (vx != 0)
            x_velocity = vx; // Permitir control aereo estilo SotN
        vx = x_velocity;

        y_velocity += GRAVITY;
        if (y_velocity > 0 &&
            many.current_state != MANY_STATE_ATTACK &&
            many.current_state != MANY_STATE_ATTACK_CROUNCH &&
            many.current_state != MANY_STATE_HURT &&
            backdash_remaining == 0)
            many_change_state(MANY_STATE_FALL);
    }

    int32_t y_velocity_before = y_velocity;
    int32_t vy = y_velocity >> FIXED_SHIFT;

    // 4. Resolucion de colisiones con el nivel
    int32_t current_x = (int32_t)many.x;
    int32_t current_y = (int32_t)(many.y >> FIXED_SHIFT);
    bool is_grounded = false;

    int32_t previous_x = current_x;

    uint8_t landed_this_frame = 0;

    /* Usamos un ancho de colision realista centrado en el sprite de 64x64 */
    level_resolve_entity_collision(level,
                                   &current_x, &current_y,
                                   &vx, &vy,
                                   MANY_COLLISION_WIDTH,
                                   MANY_COLLISION_HEIGHT,
                                   drop_through_row,
                                   &is_grounded);

    if (many.current_state == MANY_STATE_HURT)
        x_velocity = vx;

    if (drop_through_row >= 0 && current_y + MANY_COLLISION_HEIGHT > drop_through_row * TILE_SIZE + 4)
    {
        drop_through_row = -1;
    }

    if (backdash_remaining > 0)
    {
        int32_t moved_x = current_x - previous_x;

        if (moved_x < 0)
            moved_x = -moved_x;

        if (moved_x == 0 || moved_x >= backdash_remaining)
            backdash_remaining = 0;
        else
            backdash_remaining -= moved_x;

        if (backdash_remaining == 0)
            x_velocity = 0;
    }

    /* Si Many esta sobre escalera o pisando suelo */
    int32_t current_foot_x = current_x + (MANY_COLLISION_WIDTH / 2);
    int32_t resolved_feet_y = current_y + MANY_COLLISION_HEIGHT;
    int32_t stair_snap_y = 0;

    bool on_stair = level_get_stair_surface_y(level, current_foot_x, resolved_feet_y, &stair_snap_y);

    if (on_stair && (is_grounded || many.grouded || y_velocity >= 0))
    {
        /* Si los pies están cerca de la superficie diagonal de la rampa, snap exacto */
        if (resolved_feet_y >= stair_snap_y - 10 && resolved_feet_y <= stair_snap_y + 10)
        {
            current_y = stair_snap_y - MANY_COLLISION_HEIGHT;
            is_grounded = true;
        }
    }

    many.x = current_x;
    many.y = current_y * FIXED_ONE;

    if (is_grounded)
    {
        y_velocity = 0;
        if (many.current_state != MANY_STATE_HURT)
            x_velocity = 0;
        many.grouded = 1;

        /* Solo activar la animación de aterrizaje/agacharse si venía de una caída real en el aire
         * (tiempo en el aire prolongado o velocidad de caída significativa), no por salir de una escalera */
        if (!was_grounded && !on_stair && (y_velocity_before > (GRAVITY * 3)))
        {
            backdash_remaining = 0;

            if (many.current_state == MANY_STATE_ATTACK)
            {
                /* Ataque aéreo en curso: continuar de forma fluida como ataque
                 * agachado conservando el fotograma en lugar de cancelarlo. */
                many_change_state_keep_anim(MANY_STATE_ATTACK_CROUNCH);
                audio_play_sfx(AUDIO_SFX_LAND, SPEED_1X);
            }
            else if (many.current_state != MANY_STATE_HURT && many.current_state != MANY_STATE_ATTACK_CROUNCH)
            {
                landing_timer = RECOVERY_TIMER;
                landed_this_frame = 1;
                many_change_state(MANY_STATE_CROUNCH);
                /* SFX de aterrizaje: una sola vez por caida real. */
                audio_play_sfx(AUDIO_SFX_LAND, SPEED_1X);
            }
        }

        many.can_double_jump = many.reliq.has_double_jump;

        if (many.current_state != MANY_STATE_ATTACK &&
            many.current_state != MANY_STATE_ATTACK_CROUNCH &&
            many.current_state != MANY_STATE_CROUNCH &&
            many.current_state != MANY_STATE_HURT &&
            backdash_remaining == 0)
        {
            if ((held_buttons & PAD_LEFT) || (held_buttons & PAD_RIGHT))
                many_change_state(MANY_STATE_RUN);
            else
                many_change_state(MANY_STATE_IDLE);
        }
    }
    else
    {
        many.grouded = 0;
        if (vy == 0 && y_velocity < 0)
        {
            // Golpe contra techo
            y_velocity = 0;
        }
    }

    if (many.current_state == MANY_STATE_BACKDASH && backdash_remaining == 0 && !many.grouded)
    {
        many_change_state(y_velocity > 0 ? MANY_STATE_FALL : MANY_STATE_JUMP);
    }

    // 5. Animaciones
    uint8_t anim_finished = update_animation(&many.anim[many.current_state]);
    if (many.current_state == MANY_STATE_HURT)
    {
        if (hurt_timer > 0)
        {
            hurt_timer--;
            if (hurt_timer == 0)
            {
                x_velocity = 0;
                if (many.grouded)
                    many_change_state(MANY_STATE_IDLE);
                else
                    many_change_state(y_velocity > 0 ? MANY_STATE_FALL : MANY_STATE_JUMP);
            }
        }
    }
    else if (anim_finished && (many.current_state == MANY_STATE_ATTACK || many.current_state == MANY_STATE_ATTACK_CROUNCH))
    {
        if (many.grouded)
            many_change_state(many.current_state == MANY_STATE_ATTACK ? MANY_STATE_IDLE : MANY_STATE_CROUNCH);
        else
            many_change_state(y_velocity > 0 ? MANY_STATE_FALL : MANY_STATE_JUMP);
    }

    /* Sincronizar el SFX del latigo con la ventana activa del ataque (fotograma 2+).
     * No se llama desde many_draw_whip (render). */
    if (many.current_state != MANY_STATE_ATTACK && many.current_state != MANY_STATE_ATTACK_CROUNCH)
    {
        lash_sfx_played = 0;
    }
    else if (many_get_whip_hitbox(0, 0, 0, 0) && !lash_sfx_played)
    {
        audio_play_sfx(AUDIO_SFX_LASH, SPEED_1X);
        lash_sfx_played = 1;
    }

    int32_t element_source_x = (int32_t)many.x + (MANY_COLLISION_WIDTH >> 1);
    uint16_t element_damage = level_get_element_damage(
        level,
        (int32_t)many.x,
        (int32_t)(many.y >> FIXED_SHIFT),
        MANY_COLLISION_WIDTH,
        MANY_COLLISION_HEIGHT,
        &element_source_x);

    if (element_damage != 0)
        many_take_damage(&many, element_damage, element_source_x);

    if (invulnerable_timer > 0)
    {
        invulnerable_timer--;
    }

    if (!landed_this_frame && landing_timer > 0)
    {
        landing_timer--;
    }

    return GAME_STATE_GAME;
}

void many_auto_walk_step(int8_t direction)
{
    if (direction < 0)
    {
        many.direction = 0;
        many.x -= MOVE_SPEED;
    }
    else if (direction > 0)
    {
        many.direction = 1;
        many.x += MOVE_SPEED;
    }

    if (many.current_state != MANY_STATE_RUN)
    {
        many_change_state(MANY_STATE_RUN);
    }

    update_animation(&many.anim[MANY_STATE_RUN]);
}

void many_collect_relic(MANY_OBJECT *many_ptr, uint8_t relic_type)
{
    if (!many_ptr)
        return;

    audio_play_sfx(AUDIO_SFX_LIFEUP, SPEED_1X);

    switch (relic_type)
    {
    case 1: /* RELIC_IORI_HIDEOUT_KEY */
        break;
    case 2: /* RELIC_VAMPIRE_KILLER */
        many_ptr->reliq.has_vampire_killer = 1;
        break;
    case 3: /* RELIC_DOBLE_JUMP */
        many_ptr->reliq.has_double_jump = 1;
        break;
    case 4: /* RELIC_CROSS */
        many_ptr->reliq.has_cross = 1;
        break;
    case 5: /* RELIC_TAROT_CARD */
        many_ptr->reliq.has_tarot_card = 1;
        break;
    case 6: /* RELIC_HIGH_JUMP */
        many_ptr->reliq.has_high_jump = 1;
        break;
    default:
        break;
    }

    /* Disparar aviso visual estilo Symphony of the Night */
    event_banner_trigger(EVENT_BANNER_RELIC, "RELIQUIA OBTENIDA", event_banner_get_relic_name(relic_type), 120);
}
void many_collect_misc(MANY_OBJECT *many_ptr, uint8_t relic_type, uint8_t value)
{
    if (!many_ptr)
        return;

    switch (relic_type)
    {
        case 8: /* MISC_CASH */
            many_ptr->money += value;
            audio_play_sfx(AUDIO_SFX_MONEY_PICKUP, SPEED_1X);
            break;
        case 9: /* MISC_LIFE_UP */
            many_ptr->max_hp += 5;
            many_ptr->hp = many_ptr->max_hp;
            audio_play_sfx(AUDIO_SFX_LIFEUP, SPEED_1X);
            event_banner_trigger(EVENT_BANNER_LIFE_UP, "LIFE UP!", NULL, 90);
            break;
        case 10: /* MISC_POTION */
            many_ptr->hp += 50;
            if (many_ptr->hp > many_ptr->max_hp)
                many_ptr->hp = many_ptr->max_hp;
            sfx_pickup_item_start();
            break;
        case 11: /* MISC_TEA */
            if (value < MANY_TEA_STRESS_RELIEF)
                value = MANY_TEA_STRESS_RELIEF;
            if (many_ptr->stress > value)
                many_ptr->stress -= value;
            else
                many_ptr->stress = 0;
            stress_timer = 0;
            sfx_pickup_item_start();
            break;
        default:
            break;
        }
}

void many_add_stress(MANY_OBJECT *many_ptr, uint8_t amount)
{
    if (!many_ptr)
        return;

    if (amount > many_ptr->max_stress - many_ptr->stress)
        many_ptr->stress = many_ptr->max_stress;
    else
        many_ptr->stress += amount;
}

uint8_t many_get_whip_hitbox(int32_t *out_x, int32_t *out_y, int32_t *out_w, int32_t *out_h)
{
    return many_whip_active_rect(
        (int32_t)many.x,
        (int32_t)(many.y >> FIXED_SHIFT),
        NULL,
        out_x, out_y, out_w, out_h);
}

uint8_t many_get_hurtbox(const MANY_OBJECT *many_ptr, int32_t *out_x, int32_t *out_y, int32_t *out_w, int32_t *out_h)
{
    if (!many_ptr || many_ptr->hp == 0)
        return 0;

    /* Si está en animación de dolor (HURT) o tiene i-frames activos, no recibe daño */
    if (many_ptr->current_state == MANY_STATE_HURT || invulnerable_timer > 0)
        return 0;

    int32_t px = (int32_t)many_ptr->x;
    int32_t py = (int32_t)(many_ptr->y >> FIXED_SHIFT);

    /* Ancho ligeramente centrado y justo para favorecer al jugador */
    const int32_t hurt_w = 14;
    const int32_t offset_x = (MANY_COLLISION_WIDTH - hurt_w) / 2;

    if (many_ptr->current_state == MANY_STATE_CROUNCH ||
        many_ptr->current_state == MANY_STATE_ATTACK_CROUNCH)
    {
        /* Agachado: la caja de daño es más baja (cubre la mitad inferior del cuerpo) */
        const int32_t hurt_h = 24;
        const int32_t hurt_y = py + (MANY_COLLISION_HEIGHT - hurt_h);

        if (out_x) *out_x = px + offset_x;
        if (out_y) *out_y = hurt_y;
        if (out_w) *out_w = hurt_w;
        if (out_h) *out_h = hurt_h;
    }
    else
    {
        /* De pie, corriendo, saltando o atacando de pie: cubre cuerpo completo */
        const int32_t hurt_h = 44;
        const int32_t hurt_y = py + (MANY_COLLISION_HEIGHT - hurt_h);

        if (out_x) *out_x = px + offset_x;
        if (out_y) *out_y = hurt_y;
        if (out_w) *out_w = hurt_w;
        if (out_h) *out_h = hurt_h;
    }

    return 1;
}

void many_take_damage(MANY_OBJECT *many_ptr, uint16_t damage, int32_t source_x)
{
    if (!many_ptr || many_ptr->hp == 0 || invulnerable_timer > 0 || many_ptr->current_state == MANY_STATE_HURT)
        return;

    damage = game_settings_apply_damage(damage);
    uint16_t defense = (many_ptr->def > 0) ? (uint16_t)many_ptr->def : 0;
    uint16_t actual_damage = (damage > defense) ? damage - defense : 1;

    audio_play_sfx(AUDIO_SFX_PUNCH, SPEED_1X);
    if (many_ptr->hp > actual_damage)
        many_ptr->hp -= actual_damage;
    else {
        int32_t knock_dir = ((int32_t)many_ptr->x >= source_x) ? 1 : -1;
        many_ptr->direction = (knock_dir > 0) ? 0 : 1; /* Mira hacia la fuente */
        death_x_velocity = DEATH_KNOCKBACK_SPEED;
        death_lift_remaining = DEATH_INERTIAL_UP;
        death_many_up = 1;
        death_fall_limit_y = many_ptr->y > DEATH_FALL_STOP_GAP
                             ? (int32_t)(many_ptr->y - DEATH_FALL_STOP_GAP)
                             : 0;
        many_ptr->grouded = 0;
        many_ptr->hp = 0;
        audio_play_sfx(AUDIO_SFX_SCREAM, SPEED_0_75X);
        many_change_state(MANY_STATE_DIED);
        return;
    }

    /* Activar estado de daño */
    many_change_state(MANY_STATE_HURT);

    /* SFX de daño: solo tras pasar las validaciones de many_take_damage. */
    audio_play_sfx(AUDIO_SFX_SCREAM, SPEED_1X);

    /* Duración de la animación de dolor y de los frames de invulnerabilidad (i-frames) */
    hurt_timer = HURT_KNOCKBACK_FRAMES;
    invulnerable_timer = HURT_KNOCKBACK_FRAMES + 30; /* ~1 segundo total con parpadeo */

    /* Knockback clásico de Castlevania:
     * Many retrocede en dirección opuesta a la fuente del daño y sufre un leve impulso vertical */
    int32_t knock_dir = (many_ptr->x >= (uint32_t)source_x) ? 1 : -1;
    many_ptr->direction = (knock_dir > 0) ? 0 : 1; /* Mira hacia el enemigo que lo golpeó */

    x_velocity = knock_dir * 2;
    many_ptr->grouded = 0;
}

int get_next_exp(uint8_t next_level) {
    return 25 * (int)next_level * (int)next_level + 25 * (int)next_level - 50;
}

int get_hp_update(int level) {
    double hp_result = 70.0;
    // Constante precalculada: (4000.0 / 70.0) ^ (1.0 / 98.0)
    const double razon = 1.042159990771856;
    // Multiplicamos iterativamente en lugar de usar pow()
    for (int i = 1; i < level; i++) {
        hp_result *= razon;
    }
    // Reemplazo de round() para números positivos
    return (int)(hp_result + 0.5);
}

static uint32_t many_get_scaled_exp(uint16_t base_exp, uint8_t player_level, uint8_t enemy_level)
{
    if (base_exp == 0)
        return 0;

    uint32_t scaled_exp = base_exp;

    if (enemy_level > player_level)
    {
        uint8_t difference = enemy_level - player_level;
        uint32_t numerator = 1;
        uint32_t denominator = 1;

        if (difference > 5)
            difference = 5;

        for (uint8_t i = 0; i < difference; i++)
        {
            numerator *= 5;
            denominator *= 4;
        }

        scaled_exp = (scaled_exp * numerator) / denominator;
    }
    else if (enemy_level < player_level)
    {
        uint8_t difference = player_level - enemy_level;

        uint32_t multiplier = 1U << 16;

        for (uint8_t i = 0; i < difference && multiplier > 0; i++)
        {
            multiplier = (multiplier * 66) / 100;
        }

        scaled_exp = (scaled_exp * multiplier) >> 16;
        if (scaled_exp < 1)
            scaled_exp = 1;
    }

    return scaled_exp ? scaled_exp : 1;
}

void many_add_exp(MANY_OBJECT *many_ptr, uint16_t enemy_exp, uint8_t enemy_level)
{
    if (!many_ptr || many_ptr->level >= 99)
        return;

    many_ptr->exp += (int)many_get_scaled_exp(enemy_exp, many_ptr->level, enemy_level);

    while (many_ptr->level < 99 &&
           many_ptr->exp >= get_next_exp((uint8_t)(many_ptr->level + 1)))
    {
        uint8_t next_level = many_ptr->level + 1;
        many_ptr->level++;
        many_ptr->att++;
        many_ptr->def++;

        int diff = get_hp_update(next_level) - many_ptr->max_hp;
        many_ptr->max_hp+=diff;
        many_ptr->hp+=diff;

        event_banner_trigger(EVENT_BANNER_LEVEL_UP, "LEVEL UP!", NULL, 90);

        audio_play_sfx(AUDIO_SFX_LIFEUP, SPEED_1X);
    }
}