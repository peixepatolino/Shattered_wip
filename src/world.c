#include "world.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

Island g_islands[MAX_ISLANDS];
BuriedBooty g_buried[MAX_BURIED_BOOTY];
SideQuest g_quests[MAX_SIDEQUESTS];
PlayerData g_player;

#define SAVE_PATH "savegame.dat"

static void set_island(int idx, const char *name, bool is_major, RegionId reg,
                       GeoType geo, float x, float y, float radius, int danger,
                       bool corsair_hub, const char *village) {
    Island *isl = &g_islands[idx];
    memset(isl, 0, sizeof(*isl));
    strncpy(isl->name, name, sizeof(isl->name) - 1);
    isl->id = idx;
    isl->is_major = is_major;
    isl->region = reg;
    isl->geo = geo;
    isl->x = x;
    isl->y = y;
    isl->radius = radius;
    isl->danger = danger;
    isl->has_corsair_hub = corsair_hub;
    if (village && village[0]) {
        isl->has_village = true;
        strncpy(isl->village_name, village, sizeof(isl->village_name) - 1);
    }
    isl->seed = (uint32_t)(idx * 7919 + 101);
}

void world_init_islands(void) {
    set_island(0, "Port Crescent",     true, REGION_NW, GEO_CRESCENT_BAY,    360,  360, 74, 1, false, "Haven Docks");
    set_island(1, "Emerald Atoll",     true, REGION_NW, GEO_RING_ATOLL,      730,  690, 70, 2, false, "Coral Hamlet");
    set_island(2, "Sovereign Crown",   true, REGION_NE, GEO_TWIN_PENINSULAS, 1360, 340, 76, 3, true,  "Capital do Reino");
    set_island(3, "Admiralty Strait",  true, REGION_NE, GEO_SPLIT_STRAIT,    1680, 720, 72, 4, true,  "Garrison Quay");
    set_island(4, "Smuggler's Hook",   true, REGION_SW, GEO_HOOK_SPIT,       350,  1320, 72, 3, false, "Bilge Village");
    set_island(5, "Shattered Keys",    true, REGION_SW, GEO_ARCHIPELAGO,     740,  1640, 76, 4, false, "Reef Town");
    set_island(6, "Cinder Peninsula",  true, REGION_SE, GEO_PENINSULA,       1310, 1240, 72, 4, false, "Ashford Outpost");
    set_island(7, "Caldera of Dread",  true, REGION_SE, GEO_CALDERA_RING,    1670, 1660, 82, 5, false, "Obsidian Keep");

    set_island(8,  "Palm Cay",         false, REGION_NW, GEO_RING_ATOLL,      170,  190, 28, 1, false, "");
    set_island(9,  "Turtle Sandbar",   false, REGION_NW, GEO_HOOK_SPIT,       640,  210, 26, 1, false, "");
    set_island(10, "Breeze Rock",      false, REGION_NW, GEO_PENINSULA,       180,  660, 28, 1, false, "");
    set_island(11, "Lagoon Spire",     false, REGION_NW, GEO_CRESCENT_BAY,    510,  860, 26, 2, false, "");
    set_island(12, "Seagull Islet",    false, REGION_NW, GEO_ARCHIPELAGO,     890,  310, 25, 2, false, "");

    set_island(13, "Watchtower Cay",   false, REGION_NE, GEO_PENINSULA,       1120, 520, 28, 2, false, "");
    set_island(14, "King's Reef",      false, REGION_NE, GEO_RING_ATOLL,      1140, 180, 26, 3, false, "");
    set_island(15, "Beacon Spit",      false, REGION_NE, GEO_HOOK_SPIT,       1760, 240, 28, 3, false, "");
    set_island(16, "Anchor Shoal",     false, REGION_NE, GEO_SPLIT_STRAIT,    1440, 880, 26, 3, false, "");
    set_island(17, "Corsair's Rest",   false, REGION_NE, GEO_CRESCENT_BAY,    1850, 510, 28, 4, false, "");

    set_island(18, "Driftwood Cay",    false, REGION_SW, GEO_HOOK_SPIT,       160,  1120, 28, 2, false, "");
    set_island(19, "Barnacle Arch",    false, REGION_SW, GEO_ARCHIPELAGO,     620,  1180, 26, 3, false, "");
    set_island(20, "Cutlass Cove",     false, REGION_SW, GEO_CRESCENT_BAY,    180,  1720, 28, 3, false, "");
    set_island(21, "Mist Atoll",       false, REGION_SW, GEO_RING_ATOLL,      490,  1840, 26, 4, false, "");
    set_island(22, "Riptide Twin",     false, REGION_SW, GEO_TWIN_PENINSULAS, 910,  1420, 28, 4, false, "");

    set_island(23, "Brimstone Rock",   false, REGION_SE, GEO_VOLCANIC_PEAK,   1140, 1020, 28, 4, false, "");
    set_island(24, "Scorch Islet",     false, REGION_SE, GEO_CALDERA_RING,    1540, 1100, 28, 4, false, "");
    set_island(25, "Basalt Fang",      false, REGION_SE, GEO_VOLCANIC_PEAK,   1180, 1680, 28, 5, false, "");
    set_island(26, "Ember Spit",       false, REGION_SE, GEO_HOOK_SPIT,       1840, 1340, 26, 5, false, "");
    set_island(27, "Sooty Crag",       false, REGION_SE, GEO_SPLIT_STRAIT,    1420, 1860, 28, 5, false, "");
}

void world_refresh_quests(void) {
    static const char *q_titles[4] = {
        "Afundar Navios Rivais",
        "Desenterrar Tesouro",
        "Saquear Vila de Ilha",
        "Entregar Carga"
    };
    for (int i = 0; i < MAX_SIDEQUESTS; i++) {
        if (!g_quests[i].active || g_quests[i].completed) {
            g_quests[i].active = true;
            g_quests[i].completed = false;
            g_quests[i].type = i % 4;
            strncpy(g_quests[i].title, q_titles[g_quests[i].type], sizeof(g_quests[i].title) - 1);
            g_quests[i].target_island = (i * 3 + 1) % MAX_MAJOR_ISLANDS;
            g_quests[i].target_count = (g_quests[i].type == 0) ? 2 : 1;
            g_quests[i].progress = 0;
            g_quests[i].reward_gold = 120 + i * 45;
            g_quests[i].reward_xp = 60 + i * 25;
        }
    }
}

void world_new_game(void) {
    world_init_islands();
    memset(&g_player, 0, sizeof(g_player));
    memset(g_buried, 0, sizeof(g_buried));
    memset(g_quests, 0, sizeof(g_quests));

    strncpy(g_player.name, "CAPT. VANE", sizeof(g_player.name) - 1);
    g_player.ship_x = 360.0f;
    g_player.ship_y = 465.0f;
    g_player.ship_angle = -1.57f;
    g_player.docked_island = 0; /* Starts ON FOOT on Port Crescent! */
    g_player.home_base_island = -1;
    g_player.last_attacked_island = -1;

    g_player.max_hp = 100;
    g_player.hp = 100;
    g_player.ship_max_hp = 120;
    g_player.ship_hp = 120;
    g_player.gold = 250;
    g_player.level = 1;
    g_player.skill_points = 1;
    g_player.upg_hull = 1;
    g_player.upg_sails = 1;
    g_player.upg_cannons = 1;
    g_player.upg_weapons = 1;

    /* Assign story islands (randomized per region for the 4 fragments!) */
    g_player.story_step = 0;
    g_player.general_island = (rand() % 2 == 0) ? 2 : 3; /* Sovereign Crown or Admiralty Strait */
    g_player.mchearty_island = 1; /* Emerald Atoll */
    g_player.frag_islands[0] = 13 + (rand() % 5); /* Random NE island */
    g_player.frag_islands[1] = 8  + (rand() % 5); /* Random NW island */
    g_player.frag_islands[2] = 23 + (rand() % 5); /* Random SE island */
    g_player.frag_islands[3] = 18 + (rand() % 5); /* Random SW island */
    g_player.secret_island   = 0; /* Hidden secret back on Port Crescent! */

    /* Seed McHearty's buried treasure + 3 bonus chests */
    g_buried[0].active = true; g_buried[0].island_id = g_player.mchearty_island; g_buried[0].x = -20; g_buried[0].y = -15; g_buried[0].value = 250;
    g_buried[1].active = true; g_buried[1].island_id = 9;  g_buried[1].x =  22; g_buried[1].y =  18; g_buried[1].value = 180;
    g_buried[2].active = true; g_buried[2].island_id = 18; g_buried[2].x = -24; g_buried[2].y =  20; g_buried[2].value = 260;
    g_buried[3].active = true; g_buried[3].island_id = 23; g_buried[3].x =  18; g_buried[3].y = -24; g_buried[3].value = 340;

    world_refresh_quests();
}

bool world_save_game(void) {
    SaveFileData data;
    memset(&data, 0, sizeof(data));
    data.magic = SAVE_MAGIC;
    data.version = SAVE_VERSION;
    data.player = g_player;
    for (int i = 0; i < MAX_ISLANDS; i++) {
        data.base_settled[i] = g_islands[i].base_settled;
        data.base_stash[i] = g_islands[i].base_stash_booty;
        data.island_cooldown[i] = g_islands[i].on_cooldown;
    }
    memcpy(data.buried, g_buried, sizeof(g_buried));
    memcpy(data.quests, g_quests, sizeof(g_quests));

    FILE *f = fopen(SAVE_PATH, "wb");
    if (!f) return false;
    size_t written = fwrite(&data, sizeof(data), 1, f);
    fclose(f);
    return (written == 1);
}

bool world_load_game(void) {
    FILE *f = fopen(SAVE_PATH, "rb");
    if (!f) return false;
    SaveFileData data;
    size_t read = fread(&data, sizeof(data), 1, f);
    fclose(f);
    if (read != 1 || data.magic != SAVE_MAGIC || data.version != SAVE_VERSION) {
        return false;
    }
    world_init_islands();
    g_player = data.player;
    for (int i = 0; i < MAX_ISLANDS; i++) {
        g_islands[i].base_settled = data.base_settled[i];
        g_islands[i].base_stash_booty = data.base_stash[i];
        g_islands[i].on_cooldown = data.island_cooldown[i];
    }
    memcpy(g_buried, data.buried, sizeof(g_buried));
    memcpy(g_quests, data.quests, sizeof(g_quests));
    return true;
}

bool world_has_save(void) {
    FILE *f = fopen(SAVE_PATH, "rb");
    if (!f) return false;
    fclose(f);
    return true;
}

RegionId world_get_region(float x, float y) {
    if (x < 1000.0f && y < 1000.0f) return REGION_NW;
    if (x >= 1000.0f && y < 1000.0f) return REGION_NE;
    if (x < 1000.0f && y >= 1000.0f) return REGION_SW;
    return REGION_SE;
}

const char *world_region_name(RegionId r) {
    switch (r) {
        case REGION_NW: return "EMERALD SHALLOWS (NW)";
        case REGION_NE: return "SOVEREIGN STRAIT (NE)";
        case REGION_SW: return "SHATTERED SHOALS (SW)";
        default:        return "THE ASHEN MAW (SE)";
    }
}

void world_story_objective(char *out_buf, int buf_sz) {
    switch (g_player.story_step) {
        case 0:
            snprintf(out_buf, (size_t)buf_sz, "M1: FALE COM O VELHO CAPITAO [O] E ASSUMA A CHALUPA [^]");
            break;
        case 1:
            snprintf(out_buf, (size_t)buf_sz, "M2: VA ATE %s E FALE COM O GENERAL DA MARINHA",
                     g_islands[g_player.general_island].name);
            break;
        case 2:
            snprintf(out_buf, (size_t)buf_sz, "M3: SAQUEIE UMA VILA E JUNTE 1000 OURO (%d/1000)",
                     g_player.total_gold_looted);
            break;
        case 3:
            snprintf(out_buf, (size_t)buf_sz, "M4: MONTE UMA BASE PIRATA NUMA ILHA PEQUENA (300G)");
            break;
        case 4:
            snprintf(out_buf, (size_t)buf_sz, "M5: COMPRE UM BARCO MAIOR (BRIGANTINE/GALEAO) NO PORTO");
            break;
        case 5:
            snprintf(out_buf, (size_t)buf_sz, "M6: VERIFIQUE O TESOURO DE MCHEARTY EM %s",
                     g_islands[g_player.mchearty_island].name);
            break;
        case 6: {
            int f = (g_player.frag_found[0]?1:0) + (g_player.frag_found[1]?1:0)
                  + (g_player.frag_found[2]?1:0) + (g_player.frag_found[3]?1:0);
            snprintf(out_buf, (size_t)buf_sz, "M7: ACHE OS 4 FRAGMENTOS (%d/4): NE:%s NW:%s SE:%s SW:%s",
                     f,
                     g_player.frag_found[0] ? "OK" : g_islands[g_player.frag_islands[0]].name,
                     g_player.frag_found[1] ? "OK" : g_islands[g_player.frag_islands[1]].name,
                     g_player.frag_found[2] ? "OK" : g_islands[g_player.frag_islands[2]].name,
                     g_player.frag_found[3] ? "OK" : g_islands[g_player.frag_islands[3]].name);
            break;
        }
        case 7:
            snprintf(out_buf, (size_t)buf_sz, "M8: TABUA COMPLETA! RECUPERE O TESOURO SECRETO EM %s",
                     g_islands[g_player.secret_island].name);
            break;
        case 8:
            snprintf(out_buf, (size_t)buf_sz, "M9: DERROTE O NAVIO FANTASMA NO MAR E VIRE REI DOS PIRATAS!");
            break;
        case 9:
            snprintf(out_buf, (size_t)buf_sz, "M10: VA A CAPITAL (SOVEREIGN CROWN), PAGUE E VIRE CORSARIO!");
            break;
        default:
            snprintf(out_buf, (size_t)buf_sz, "CORSARIO! NAVIO SECRETO 8 CANHOES ATIVO! CACE PIRATAS!");
            break;
    }
}

void world_add_xp(int amount) {
    if (g_player.level >= MAX_PLAYER_LEVEL) return;
    g_player.xp += amount;
    int needed = g_player.level * 100;
    while (g_player.xp >= needed && g_player.level < MAX_PLAYER_LEVEL) {
        g_player.xp -= needed;
        g_player.level++;
        g_player.skill_points++;
        g_player.max_hp += 10;
        g_player.hp = g_player.max_hp;
        needed = g_player.level * 100;
    }
}

int world_calc_enemy_level(int base_danger) {
    int gear_bonus = g_player.sword_tier * 2 + g_player.gun_tier * 2 + g_player.outfit_tier
                   + g_player.ship_class * 2 + (g_player.upg_weapons - 1)
                   + (g_player.upg_cannons - 1) / 2;
    int lv = g_player.level + gear_bonus / 2 + (base_danger - 1);
    if (lv < 1) lv = 1;
    if (lv > MAX_ENEMY_LEVEL) lv = MAX_ENEMY_LEVEL;
    return lv;
}

void world_mark_island_attacked(int isl_id) {
    if (isl_id < 0 || isl_id >= MAX_ISLANDS) return;
    if (g_player.last_attacked_island != isl_id) {
        for (int i = 0; i < MAX_ISLANDS; i++) {
            g_islands[i].on_cooldown = false;
        }
        g_player.last_attacked_island = isl_id;
    }
    g_islands[isl_id].on_cooldown = true;
}

void world_grid_coord(float x, float y, char *out_buf) {
    int col = (int)(x / CELL_SIZE);
    int row = (int)(y / CELL_SIZE) + 1;
    if (col < 0) col = 0;
    if (col > 7) col = 7;
    if (row < 1) row = 1;
    if (row > 8) row = 8;
    out_buf[0] = (char)('A' + col);
    out_buf[1] = (char)('0' + row);
    out_buf[2] = '\0';
}
