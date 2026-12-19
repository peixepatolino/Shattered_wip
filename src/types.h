#ifndef TYPES_H
#define TYPES_H

#include <stdint.h>
#include <stdbool.h>

#define SCREEN_W 480
#define SCREEN_H 272
#define WORLD_SIZE 2000.0f
#define GRID_DIVS 8
#define CELL_SIZE (WORLD_SIZE / GRID_DIVS)

#define MAX_MAJOR_ISLANDS 8
#define MAX_BASE_ISLANDS 20
#define MAX_ISLANDS (MAX_MAJOR_ISLANDS + MAX_BASE_ISLANDS)
#define MAX_BURIED_BOOTY 32
#define MAX_ENEMIES 12
#define MAX_PROJECTILES 48
#define MAX_SIDEQUESTS 6
#define MAX_LAND_FOES 10

#define MAX_PLAYER_LEVEL 50
#define MAX_ENEMY_LEVEL 20

#define COL_RGBA(r, g, b, a) (((uint32_t)(a) << 24) | ((uint32_t)(b) << 16) | ((uint32_t)(g) << 8) | (uint32_t)(r))
#define COL_RGB(r, g, b)     COL_RGBA(r, g, b, 255)

typedef enum {
    GEO_CRESCENT_BAY = 0,
    GEO_RING_ATOLL,
    GEO_TWIN_PENINSULAS,
    GEO_ARCHIPELAGO,
    GEO_SPLIT_STRAIT,
    GEO_HOOK_SPIT,
    GEO_PENINSULA,
    GEO_CALDERA_RING,
    GEO_VOLCANIC_PEAK
} GeoType;

typedef enum {
    REGION_NW = 0, /* Emerald Shallows */
    REGION_NE = 1, /* Sovereign Strait */
    REGION_SW = 2, /* Shattered Shoals */
    REGION_SE = 3  /* The Ashen Maw */
} RegionId;

typedef enum {
    FACTION_PIRATE = 0,
    FACTION_CORSAIR = 1,
    FACTION_MARINE = 2
} FactionType;

typedef enum {
    TOOL_SWORD = 0,
    TOOL_GUN = 1,
    TOOL_SHOVEL = 2,
    TOOL_HAMMER = 3,
    TOOL_COUNT = 4
} ToolType;

typedef enum {
    STATE_TITLE = 0,
    STATE_TUTORIAL,
    STATE_CHAR_CREATE,
    STATE_SAILING,
    STATE_ON_FOOT,
    STATE_PORT_MENU,
    STATE_WORLD_MAP,
    STATE_QUEST_LOG
} GameState;

typedef struct {
    char name[40];
    int id;
    bool is_major;
    RegionId region;
    GeoType geo;
    float x, y;
    float radius;
    int danger;
    bool has_corsair_hub;
    bool has_village;
    char village_name[32];
    bool base_settled;
    int base_stash_booty;
    bool on_cooldown;
    uint32_t seed;
} Island;

typedef struct {
    bool active;
    int island_id;
    float x, y;
    int value;
} BuriedBooty;

typedef struct {
    bool active;
    bool completed;
    int type;
    char title[48];
    int target_island;
    int target_count;
    int progress;
    int reward_gold;
    int reward_xp;
} SideQuest;

typedef struct {
    char name[24];
    int skin_idx;
    int hat_idx;
    int coat_idx;
    int trait_idx;

    float ship_x, ship_y;
    float ship_angle;
    float ship_speed;
    int docked_island;
    float foot_x, foot_y;
    float foot_angle;

    int hp, max_hp;
    int ship_hp, ship_max_hp;
    int gold;
    int unsold_booty;
    int bounty;
    bool is_corsair;
    int level;
    int xp;
    int skill_points;

    int skill_seafaring;
    int skill_swashbuckler;
    int skill_infamy;

    int ship_class;
    int sword_tier;
    int gun_tier;
    int outfit_tier;

    int upg_hull;
    int upg_sails;
    int upg_cannons;
    int upg_weapons;

    int story_chapter;
    int compass_shards;
    int home_base_island;
    int last_attacked_island;
    int active_tool;
} PlayerData;

typedef struct {
    bool active;
    FactionType faction;
    float x, y;
    float angle;
    float speed;
    int level;
    int hp, max_hp;
    float fire_cooldown;
    int bounty_value;
    int booty_drop;
    bool is_boss;
} EnemyShip;

typedef struct {
    bool active;
    float x, y;
    float vx, vy;
    bool from_player;
    bool is_land;
    int damage;
    float life;
} Projectile;

typedef struct {
    bool active;
    float x, y;
    float angle;
    float walk_phase;
    int level;
    int hp, max_hp;
    float attack_cd;
    float swing_anim;
    bool is_guard;
    bool is_ranged;
    bool is_merchant; /* Dedicated Shopkeeper NPC on Major Islands */
    int dialog_id;
} LandFoe;

typedef struct {
    uint32_t magic;
    uint32_t version;
    PlayerData player;
    bool base_settled[MAX_ISLANDS];
    int base_stash[MAX_ISLANDS];
    bool island_cooldown[MAX_ISLANDS];
    BuriedBooty buried[MAX_BURIED_BOOTY];
    SideQuest quests[MAX_SIDEQUESTS];
} SaveFileData;

#define SAVE_MAGIC 0x53523430 /* 'SR40' */
#define SAVE_VERSION 4

#endif
