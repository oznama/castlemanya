#include "game_settings.h"

#include <limits.h>

static GameDifficulty s_difficulty = GAME_DIFFICULTY_NORMAL;
static GameLanguage s_language = GAME_LANGUAGE_POLITE;

void game_settings_reset(void)
{
    s_difficulty = GAME_DIFFICULTY_NORMAL;
    s_language = GAME_LANGUAGE_POLITE;
}

GameDifficulty game_settings_get_difficulty(void)
{
    return s_difficulty;
}

void game_settings_set_difficulty(GameDifficulty difficulty)
{
    if (difficulty == GAME_DIFFICULTY_NORMAL ||
        difficulty == GAME_DIFFICULTY_HARD)
    {
        s_difficulty = difficulty;
    }
}

GameLanguage game_settings_get_language(void)
{
    return s_language;
}

void game_settings_set_language(GameLanguage language)
{
    if (language == GAME_LANGUAGE_POLITE ||
        language == GAME_LANGUAGE_RUDE)
    {
        s_language = language;
    }
}

uint16_t game_settings_apply_damage(uint16_t damage)
{
    if (s_difficulty != GAME_DIFFICULTY_HARD)
        return damage;

    uint32_t adjusted_damage = (uint32_t)damage + ((uint32_t)damage / 2U);
    return adjusted_damage > UINT16_MAX ? UINT16_MAX : (uint16_t)adjusted_damage;
}
