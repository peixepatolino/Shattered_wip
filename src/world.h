#ifndef WORLD_H
#define WORLD_H

#include "types.h"

extern Island g_islands[MAX_ISLANDS];
extern BuriedBooty g_buried[MAX_BURIED_BOOTY];
extern SideQuest g_quests[MAX_SIDEQUESTS];
extern PlayerData g_player;

void world_init_islands(void);
void world_new_game(void);
bool world_save_game(void);
bool world_load_game(void);
bool world_has_save(void);
RegionId world_get_region(float x, float y);
const char *world_region_name(RegionId r);
void world_story_objective(char *out_buf, int buf_sz);
void world_add_xp(int amount);
int world_calc_enemy_level(int base_danger);
void world_mark_island_attacked(int isl_id);
void world_refresh_quests(void);
void world_grid_coord(float x, float y, char *out_buf);

#endif
