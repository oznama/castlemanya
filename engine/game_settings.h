#pragma once

#include <stdint.h>

typedef enum
{
    GAME_DIFFICULTY_NORMAL = 0,
    GAME_DIFFICULTY_HARD
} GameDifficulty;

typedef enum
{
    GAME_LANGUAGE_POLITE = 0,
    GAME_LANGUAGE_RUDE
} GameLanguage;

void game_settings_reset(void);
GameDifficulty game_settings_get_difficulty(void);
void game_settings_set_difficulty(GameDifficulty difficulty);
GameLanguage game_settings_get_language(void);
void game_settings_set_language(GameLanguage language);
uint16_t game_settings_apply_damage(uint16_t damage);
