#pragma once

#include <stdint.h>
#include "../graphics/sprite.h"

/* Tipos de enemigos soportados en el juego */
typedef enum
{
    ENEMY_NONE = 0,
    ENEMY_BAT,
    ENEMY_ZOMBIE,
    ENEMY_SKELETON,
    ENEMY_SKELETON_SOLDIER,
    ENEMY_FLYING_DEMON,
    ENEMY_IORI,
    ENEMY_OZIEL,
    ENEMY_MERMAN,
    ENEMY_AXE_LORD_BLUE,
    ENEMY_SOLDIER_LANCE,
    ENEMY_TYPE_COUNT
} EnemyType;

typedef enum
{
    ENEMY_CONVERSATION_MANUAL = 0,
    ENEMY_CONVERSATION_AUTO
} EnemyConversationTrigger;

typedef enum {
    WEAPON_TYPE_NONE = 0,
    WEAPON_TYPE_ATTACHED,  /* Arma física acoplada al enemigo (ej. Cuchillo Skeleton soldier) */
    WEAPON_TYPE_PROJECTILE /* Arma arrojadiza/parabólica independiente (ej. Hueso Skeleton) */
} EnemyWeaponType;

/* Categorías de enemigos para definir comportamiento y duración de muerte */
typedef enum
{
    ENEMY_CATEGORY_NORMAL = 0,
    ENEMY_CATEGORY_SUBENEMY,
    ENEMY_CATEGORY_BOSS
} EnemyCategory;

#define ENEMY_DEATH_DURATION_NORMAL    30
#define ENEMY_DEATH_DURATION_SUBENEMY  60
#define ENEMY_DEATH_DURATION_BOSS      300

/* Estructura genérica para todos los enemigos del juego */
typedef struct
{
    // Identificación y tipo
    uint16_t id; // ID estable único del enemigo
    EnemyType type;
    EnemyWeaponType weaponType;
    uint8_t active;
    uint8_t state; // Estado interno del enemigo específico
    uint16_t progress_id;
    uint16_t conversation_id;
    uint16_t conversation_range_x;
    uint8_t conversation_portrait_id;
    uint8_t conversation_trigger;
    uint8_t conversation_start_state;
    uint8_t conversation_end_state;
    uint8_t conversation_repeatable;

    // Posición y física
    int32_t x;          // Coordenada X en espacio de mundo
    int32_t y;          // Coordenada Y en espacio de mundo
    int32_t initial_x;  // Posición X inicial para reaparición
    int32_t initial_y;  // Posición Y inicial para reaparición
    int32_t target_x;   // Posicion X destino
    int32_t target_y;   // Posicion Y destino
    int32_t return_x;   // Posicion X de retorno (trayectorias suaves, ej. Flying Demon)
    int32_t return_y;
    int32_t attack_start_x; // Origen X de la trayectoria de ataque actual
    int32_t attack_start_y; // Origen Y de la trayectoria de ataque actual
    uint16_t attack_timer;  // Progreso (frames) de la trayectoria de ataque actual
    uint16_t attack_duration; // Duracion total (frames) de la trayectoria actual
    int16_t velocity_x; // Velocidad horizontal
    int16_t velocity_y; // Velocidad vertical
    uint8_t direction;  // 0: Izquierda, 1: Derecha

    // Atributos de combate y RPG
    int16_t hp;                 // Puntos de vida actuales
    int16_t max_hp;             // Vida máxima
    uint8_t level;              // Nivel usado para escalar la experiencia otorgada
    uint16_t damage;            // Daño infligido al jugador Many
    uint16_t exp;               // Experiencia otorgada al ser derrotado
    uint8_t invulnerable_timer; // Temporizador de invulnerabilidad / parpadeo de daño
    uint8_t hit_this_attack; /* Ya recibió daño durante este ataque */
    uint16_t respawn_timer;     // Temporizador de reaparición dinámico (ej. Zombie SotN)
    uint8_t attack_cooldown_timer; // Cooldown/descanso tras atacar (Skeleton) o carga (Flying Demon)
    uint8_t combat_state;       // Subestado interno de combate específico del enemigo

    // Hitbox y animación
    int16_t col_w;      // Ancho de la caja de colisión
    int16_t col_h;      // Alto de la caja de colisión
    SPRITE_OBJECT anim; // Manejo de frames, timers y velocidad de animación
    int16_t weapon_offset;

    // Estado y animación de muerte
    EnemyCategory category;
    uint8_t is_dying;           /* 1 mientras se reproduce la animación de muerte */
    uint16_t death_timer;       /* Frame actual de la animación de muerte */
    uint16_t death_duration;    /* Duración total de la animación de muerte */
    uint8_t death_state;        /* Subestado interno de muerte si se requiere */

    // Arma proyectil
    uint8_t weapon_fired;
    uint8_t projectile_active;
    int32_t projectile_u;
    int32_t projectile_v;
    int32_t projectile_x_fp;
    int32_t projectile_y_fp;
    int32_t projectile_vx_fp;
    int32_t projectile_vy_fp;
} Enemy;

/* 
 * Inicializa el sistema global de enemigos
 * Retorna 0 si los recursos de la habitación se cargaron; -1 si hubo error.
 */
int enemy_system_init(uint8_t currentLevel, uint8_t currentRoom);

/* Inicializa un enemigo según su tipo con valores predeterminados */
void enemy_init(Enemy *enemy, EnemyType type, int32_t x, int32_t y);

/* Restablece un enemigo a su estado y posición original al recargar la habitación */
void enemy_reset(Enemy *enemy);

/* Actualiza la lógica, movimiento e IA del enemigo */
void enemy_update(Enemy *enemy, int32_t many_x, int32_t many_y, int32_t level_w, int32_t level_h);

/* Renderiza el enemigo en pantalla aplicando el offset de la cámara */
void enemy_render(Enemy *enemy, int32_t cam_x, int32_t cam_y);

/* Aplica daño a un enemigo. Retorna 1 si el enemigo murió con este golpe */
uint8_t enemy_take_damage(Enemy *enemy, uint16_t damage);

void enemy_begin_death(Enemy *enemy);