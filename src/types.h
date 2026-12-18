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
#define MAX_ENEMIES 16
#define MAX_PROJECTILES 48
#define MAX_SIDEQUESTS 6
#define MAX_LAND_FOES 8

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
    REGION_SE = 3  /* Ashen Maw */
} RegionId;

typedef enum {
    FACTION_PIRATE = 0,
    FACTION_CORSAIR = 1,
    FACTION_MARINE = 2
} FactionType;

typedef enum {
    STATE_TITLE = 0,
    STATE_CHAR_CREATE,
    STATE_SAILING,
    STATE_ON_FOOT,
    STATE_PORT_MENU,
    STATE_WORLD_MAP,
    STATE_SKILL_MENU,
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
    int village_loot_timer; /* >0 if recently looted */
    bool base_settled;
    int base_stash_booty;
    uint32_t seed;
} Island;

typedef struct {
    bool active;
    int island_id;
    float x, y; /* world coords or local island coords */
    int value;
} BuriedBooty;

typedef struct {
    bool active;
    bool completed;
    int type; /* 0: Hunt ship, 1: Dig treasure, 2: Raid village, 3: Deliver cargo */
    char title[48];
    int target_island;
    int target_count;
    int progress;
    int reward_gold;
    int reward_xp;
} SideQuest;

typedef struct {
    /* Character Creation */
    char name[24];
    int skin_idx;
    int hat_idx;
    int coat_idx;
    int trait_idx; /* 0: Navigator, 1: Duelist, 2: Smuggler */

    /* World & Mode Position */
    float ship_x, ship_y;
    float ship_angle;
    float ship_speed;
    int docked_island;
    float foot_x, foot_y;
    float foot_angle;

    /* Stats & Progression */
    int hp, max_hp;
    int ship_hp, ship_max_hp;
    int gold;
    int unsold_booty;
    int bounty;
    bool is_corsair;
    int level;
    int xp;
    int skill_points;

    /* Skill Trees (0..5 each) */
    int skill_seafaring;   /* Speed & cannon reload */
    int skill_swashbuckler;/* Sword/gun dmg & max HP */
    int skill_infamy;      /* Booty sell bonus & loot */

    /* Gear & Ship Tiers (0..2) and Upgrades (1..5) */
    int ship_class;        /* 0: Sloop, 1: Brigantine, 2: Galleon */
    int sword_tier;        /* 0: Rusty Cutlass, 1: Steel Saber, 2: Sovereign Blade */
    int gun_tier;          /* 0: Flintlock, 1: Twin Pistols, 2: Blunderbuss */
    int outfit_tier;       /* 0: Deckhand, 1: Buccaneer Coat, 2: Admiral Regalia */

    int upg_hull;          /* 1..5 */
    int upg_sails;         /* 1..5 */
    int upg_cannons;       /* 1..5 */
    int upg_weapons;       /* 1..5 */

    /* Story & Persistence */
    int story_chapter;     /* 0..5 (5 = Sovereign defeated) */
    int compass_shards;    /* 0..4 */
    int home_base_island;  /* -1 if none */
} PlayerData;

typedef struct {
    bool active;
    FactionType faction;
    float x, y;
    float angle;
    float speed;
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
    int hp, max_hp;
    float attack_cd;
    bool is_guard;
} LandFoe;

typedef struct {
    uint32_t magic;
    uint32_t version;
    PlayerData player;
    bool base_settled[MAX_ISLANDS];
    int base_stash[MAX_ISLANDS];
    BuriedBooty buried[MAX_BURIED_BOOTY];
    SideQuest quests[MAX_SIDEQUESTS];
} SaveFileData;

#define SAVE_MAGIC 0x53525053 /* 'SRPS' */
#define SAVE_VERSION 1

#endif
