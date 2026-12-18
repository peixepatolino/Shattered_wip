#define SDL_MAIN_HANDLED
#include <SDL2/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#ifdef PSP
#include <pspkernel.h>
PSP_MODULE_INFO("ShatteredReaches3D", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);
#endif

#include "types.h"
#include "font.h"
#include "audio.h"
#include "models.h"
#include "world.h"

/* PSP SDL2 Joystick Button Indices */
enum {
    BTN_TRIANGLE = 0,
    BTN_CIRCLE   = 1,
    BTN_CROSS    = 2,
    BTN_SQUARE   = 3,
    BTN_L        = 4,
    BTN_R        = 5,
    BTN_DOWN     = 6,
    BTN_LEFT     = 7,
    BTN_UP       = 8,
    BTN_RIGHT    = 9,
    BTN_SELECT   = 10,
    BTN_START    = 11,
    BTN_COUNT    = 12
};

typedef struct {
    bool held[BTN_COUNT];
    bool pressed[BTN_COUNT];
    float axis_x;
    float axis_y;
} InputState;

static InputState g_in;
static GameState g_state = STATE_TITLE;
static int g_menu_idx = 0;
static int g_port_tab = 0;
static char g_toast[64] = "";
static float g_toast_timer = 0.0f;

static EnemyShip g_enemies[MAX_ENEMIES];
static Projectile g_projs[MAX_PROJECTILES];
static LandFoe g_foes[MAX_LAND_FOES];
static float g_cannon_cd = 0.0f;
static float g_sword_cd = 0.0f;
static float g_gun_cd = 0.0f;
static float g_sword_anim = 0.0f;
static float g_spawn_timer = 4.0f;
static bool g_village_raided_this_visit = false;

static const char *NAME_PRESETS[4] = { "CAPT. VANE", "ANNE BONNY", "RED RACKHAM", "DRAKE IRON" };
static const char *TRAIT_NAMES[3]  = { "NAVIGATOR (+SPD)", "DUELIST (+DMG)", "SMUGGLER (+GOLD)" };
static const SDL_Color SKIN_COLS[4] = {
    {235, 195, 155, 255}, {205, 155, 110, 255}, {150, 100, 65, 255}, {95, 62, 42, 255}
};
static const SDL_Color COAT_COLS[4] = {
    {155, 32, 36, 255}, {28, 62, 128, 255}, {32, 118, 68, 255}, {58, 48, 68, 255}
};
static const SDL_Color HAT_COLS[4] = {
    {35, 30, 32, 255}, {110, 62, 28, 255}, {180, 145, 50, 255}, {135, 25, 35, 255}
};

static void show_toast(const char *msg) {
    strncpy(g_toast, msg, sizeof(g_toast) - 1);
    g_toast[sizeof(g_toast) - 1] = '\0';
    g_toast_timer = 2.8f;
}

static void update_quest_progress(int type, int island_id) {
    for (int i = 0; i < MAX_SIDEQUESTS; i++) {
        SideQuest *q = &g_quests[i];
        if (!q->active || q->completed) continue;
        if (q->type == type && (type == 0 || q->target_island == island_id || type == 1)) {
            q->progress++;
            if (q->progress >= q->target_count) {
                q->completed = true;
                g_player.gold += q->reward_gold;
                world_add_xp(q->reward_xp);
                audio_play(SFX_LEVELUP);
                show_toast("SIDEQUEST COMPLETE! +GOLD & XP");
                world_save_game();
            }
        }
    }
}

static void check_story_progress(int island_id, bool killed_boss) {
    if (g_player.story_chapter == 0 && island_id == 1) {
        g_player.story_chapter = 1; g_player.compass_shards = 1;
        g_player.gold += 200; world_add_xp(120);
        audio_play(SFX_LEVELUP); show_toast("COMPASS SHARD 1 FOUND! ON TO SOVEREIGN CROWN");
        world_save_game();
    } else if (g_player.story_chapter == 1 && island_id == 2) {
        g_player.story_chapter = 2; g_player.compass_shards = 2;
        g_player.gold += 300; world_add_xp(160);
        audio_play(SFX_LEVELUP); show_toast("COMPASS SHARD 2 FOUND! HEAD TO SMUGGLER'S HOOK");
        world_save_game();
    } else if (g_player.story_chapter == 2 && island_id == 4) {
        g_player.story_chapter = 3; g_player.compass_shards = 3;
        g_player.gold += 400; world_add_xp(220);
        audio_play(SFX_LEVELUP); show_toast("COMPASS SHARD 3 FOUND! SAIL TO CINDER PENINSULA");
        world_save_game();
    } else if (g_player.story_chapter == 3 && island_id == 6) {
        g_player.story_chapter = 4; g_player.compass_shards = 4;
        g_player.gold += 500; world_add_xp(300);
        audio_play(SFX_LEVELUP); show_toast("ALL 4 SHARDS! SINK DREAD SOVEREIGN AT CALDERA!");
        world_save_game();
    } else if (g_player.story_chapter == 4 && killed_boss) {
        g_player.story_chapter = 5;
        g_player.gold += 1500; world_add_xp(600);
        audio_play(SFX_LEVELUP); show_toast("VICTORY! YOU RULE THE SHATTERED REACHES!");
        world_save_game();
    }
}

static void spawn_enemy_ship(bool force_boss) {
    int slot = -1;
    for (int i = 0; i < MAX_ENEMIES; i++) {
        if (!g_enemies[i].active) { slot = i; break; }
    }
    if (slot < 0) return;

    EnemyShip *e = &g_enemies[slot];
    memset(e, 0, sizeof(*e));
    e->active = true;

    if (force_boss) {
        e->is_boss = true;
        e->faction = FACTION_MARINE;
        e->x = 1670.0f; e->y = 1540.0f;
        e->max_hp = 260; e->hp = 260;
        e->speed = 46.0f;
        e->bounty_value = 300;
        e->booty_drop = 600;
        return;
    }

    float ang = ((float)(rand() % 628)) / 100.0f;
    float dist = 210.0f + (float)(rand() % 90);
    e->x = g_player.ship_x + cosf(ang) * dist;
    e->y = g_player.ship_y + sinf(ang) * dist;
    if (e->x < 60) e->x = 60;
    if (e->x > WORLD_SIZE - 60) e->x = WORLD_SIZE - 60;
    if (e->y < 60) e->y = 60;
    if (e->y > WORLD_SIZE - 60) e->y = WORLD_SIZE - 60;

    RegionId reg = world_get_region(e->x, e->y);
    int r = rand() % 100;
    if (reg == REGION_NE || g_player.bounty >= 200) {
        e->faction = (r < 60) ? FACTION_MARINE : ((r < 85) ? FACTION_CORSAIR : FACTION_PIRATE);
    } else if (reg == REGION_SW) {
        e->faction = (r < 75) ? FACTION_PIRATE : FACTION_CORSAIR;
    } else {
        e->faction = (r < 50) ? FACTION_PIRATE : ((r < 80) ? FACTION_CORSAIR : FACTION_MARINE);
    }

    int tier = (int)reg + 1;
    e->max_hp = 50 + tier * 25;
    e->hp = e->max_hp;
    e->speed = 32.0f + (float)tier * 6.0f;
    e->angle = ang + 3.14f;
    e->bounty_value = 40 + tier * 25;
    e->booty_drop = 75 + tier * 40;
}

static void fire_projectile(float x, float y, float ang, float spd, bool from_player, bool is_land, int dmg) {
    for (int i = 0; i < MAX_PROJECTILES; i++) {
        if (!g_projs[i].active) {
            g_projs[i].active = true;
            g_projs[i].x = x; g_projs[i].y = y;
            g_projs[i].vx = cosf(ang) * spd;
            g_projs[i].vy = sinf(ang) * spd;
            g_projs[i].from_player = from_player;
            g_projs[i].is_land = is_land;
            g_projs[i].damage = dmg;
            g_projs[i].life = is_land ? 0.75f : 1.5f;
            break;
        }
    }
}

static void enter_island_on_foot(int isl_id) {
    g_player.docked_island = isl_id;
    /* Local 3D island arena: -120..120 in X and Y, player starts at south beach */
    g_player.foot_x = 0.0f;
    g_player.foot_y = 85.0f;
    g_player.foot_angle = -1.57f;
    g_village_raided_this_visit = false;
    memset(g_foes, 0, sizeof(g_foes));
    memset(g_projs, 0, sizeof(g_projs));

    Island *isl = &g_islands[isl_id];
    int foe_count = isl->is_major ? (3 + isl->danger) : (2 + isl->danger / 2);
    if (foe_count > MAX_LAND_FOES) foe_count = MAX_LAND_FOES;
    for (int i = 0; i < foe_count; i++) {
        g_foes[i].active = true;
        g_foes[i].x = (float)((i % 3) * 42 - 42);
        g_foes[i].y = -45.0f + (float)((i / 3) * 38);
        g_foes[i].max_hp = 40 + isl->danger * 14;
        g_foes[i].hp = g_foes[i].max_hp;
        g_foes[i].is_guard = isl->is_major;
    }

    check_story_progress(isl_id, false);
    g_state = STATE_ON_FOOT;
}

static void read_input(SDL_Joystick *joy) {
    bool prev[BTN_COUNT];
    memcpy(prev, g_in.held, sizeof(prev));
    memset(g_in.held, 0, sizeof(g_in.held));
    g_in.axis_x = 0.0f;
    g_in.axis_y = 0.0f;

    if (joy) {
        for (int b = 0; b < BTN_COUNT; b++) {
            if (SDL_JoystickGetButton(joy, b)) g_in.held[b] = true;
        }
        int ax = SDL_JoystickGetAxis(joy, 0);
        int ay = SDL_JoystickGetAxis(joy, 1);
        if (abs(ax) > 4500) g_in.axis_x = (float)ax / 32767.0f;
        if (abs(ay) > 4500) g_in.axis_y = (float)ay / 32767.0f;
    }

    const Uint8 *ks = SDL_GetKeyboardState(NULL);
    if (ks[SDL_SCANCODE_UP] || ks[SDL_SCANCODE_W])    g_in.held[BTN_UP] = true;
    if (ks[SDL_SCANCODE_DOWN] || ks[SDL_SCANCODE_S])  g_in.held[BTN_DOWN] = true;
    if (ks[SDL_SCANCODE_LEFT] || ks[SDL_SCANCODE_A])  g_in.held[BTN_LEFT] = true;
    if (ks[SDL_SCANCODE_RIGHT] || ks[SDL_SCANCODE_D]) g_in.held[BTN_RIGHT] = true;
    if (ks[SDL_SCANCODE_Z] || ks[SDL_SCANCODE_RETURN])g_in.held[BTN_CROSS] = true;
    if (ks[SDL_SCANCODE_X] || ks[SDL_SCANCODE_ESCAPE])g_in.held[BTN_CIRCLE] = true;
    if (ks[SDL_SCANCODE_C])                           g_in.held[BTN_SQUARE] = true;
    if (ks[SDL_SCANCODE_V])                           g_in.held[BTN_TRIANGLE] = true;
    if (ks[SDL_SCANCODE_Q])                           g_in.held[BTN_L] = true;
    if (ks[SDL_SCANCODE_E] || ks[SDL_SCANCODE_SPACE]) g_in.held[BTN_R] = true;
    if (ks[SDL_SCANCODE_M] || ks[SDL_SCANCODE_TAB])   g_in.held[BTN_SELECT] = true;
    if (ks[SDL_SCANCODE_P])                           g_in.held[BTN_START] = true;

    for (int b = 0; b < BTN_COUNT; b++) {
        g_in.pressed[b] = (g_in.held[b] && !prev[b]);
    }
}

static void settle_or_use_base(int isl_id) {
    Island *b = &g_islands[isl_id];
    if (b->is_major) return;
    if (!b->base_settled) {
        if (g_player.gold >= 300) {
            g_player.gold -= 300;
            b->base_settled = true;
            g_player.home_base_island = isl_id;
            audio_play(SFX_LEVELUP);
            show_toast("PIRATE BASE BUILT! FREE REPAIRS & STASH");
            world_save_game();
        } else {
            show_toast("NEED 300G TO BUILD BASE ON THIS ISLAND");
        }
    } else {
        g_player.ship_hp = g_player.ship_max_hp;
        g_player.hp = g_player.max_hp;
        if (g_player.unsold_booty > 0) {
            b->base_stash_booty += g_player.unsold_booty;
            g_player.unsold_booty = 0;
            show_toast("SHIP REPAIRED & BOOTY STASHED AT BASE!");
        } else if (b->base_stash_booty > 0) {
            g_player.unsold_booty += b->base_stash_booty;
            b->base_stash_booty = 0;
            show_toast("RETRIEVED STASHED BOOTY FROM BASE!");
        } else {
            show_toast("BASE VISIT: HULL & HP FULLY REPAIRED!");
        }
        audio_play(SFX_COIN);
        world_save_game();
    }
}

static void update_sailing(float dt) {
    float steer = g_in.axis_x;
    if (g_in.held[BTN_LEFT])  steer = -1.0f;
    if (g_in.held[BTN_RIGHT]) steer = 1.0f;

    float throttle = -g_in.axis_y;
    if (g_in.held[BTN_UP])   throttle = 1.0f;
    if (g_in.held[BTN_DOWN]) throttle = -0.5f;

    float max_spd = 75.0f + g_player.upg_sails * 12.0f + g_player.skill_seafaring * 8.0f
                    + (g_player.trait_idx == 0 ? 15.0f : 0.0f) - g_player.ship_class * 4.0f;
    g_player.ship_angle += steer * 2.1f * dt;
    g_player.ship_speed += throttle * 95.0f * dt;
    if (g_player.ship_speed > max_spd) g_player.ship_speed = max_spd;
    if (g_player.ship_speed < -25.0f)  g_player.ship_speed = -25.0f;
    if (fabsf(throttle) < 0.05f) g_player.ship_speed *= (1.0f - 1.2f * dt);

    g_player.ship_x += cosf(g_player.ship_angle) * g_player.ship_speed * dt;
    g_player.ship_y += sinf(g_player.ship_angle) * g_player.ship_speed * dt;

    if (g_player.ship_x < 20) g_player.ship_x = 20;
    if (g_player.ship_x > WORLD_SIZE - 20) g_player.ship_x = WORLD_SIZE - 20;
    if (g_player.ship_y < 20) g_player.ship_y = 20;
    if (g_player.ship_y > WORLD_SIZE - 20) g_player.ship_y = WORLD_SIZE - 20;

    int near_isl = -1;
    for (int i = 0; i < MAX_ISLANDS; i++) {
        float dx = g_player.ship_x - g_islands[i].x;
        float dy = g_player.ship_y - g_islands[i].y;
        float dist = sqrtf(dx * dx + dy * dy);
        if (dist < g_islands[i].radius + 26.0f) {
            near_isl = i;
            if (dist < g_islands[i].radius + 10.0f && dist > 0.1f) {
                g_player.ship_x = g_islands[i].x + (dx / dist) * (g_islands[i].radius + 10.0f);
                g_player.ship_y = g_islands[i].y + (dy / dist) * (g_islands[i].radius + 10.0f);
                g_player.ship_speed *= 0.4f;
            }
            break;
        }
    }

    if (near_isl >= 0) {
        if (g_in.pressed[BTN_CROSS]) {
            enter_island_on_foot(near_isl);
            return;
        }
        if (g_in.pressed[BTN_TRIANGLE]) {
            if (g_islands[near_isl].is_major) {
                g_player.docked_island = near_isl;
                g_port_tab = 0;
                g_menu_idx = 0;
                g_state = STATE_PORT_MENU;
                world_save_game();
                return;
            } else {
                settle_or_use_base(near_isl);
            }
        }
    }

    if (g_cannon_cd > 0.0f) g_cannon_cd -= dt;
    if ((g_in.pressed[BTN_R] || g_in.pressed[BTN_L]) && g_cannon_cd <= 0.0f) {
        int dmg = 20 + g_player.upg_cannons * 7 + g_player.ship_class * 8;
        float aim = g_in.pressed[BTN_R] ? g_player.ship_angle : (g_player.ship_angle + 1.57f);
        fire_projectile(g_player.ship_x, g_player.ship_y, aim, 220.0f, true, false, dmg);
        if (g_player.ship_class >= 1) {
            fire_projectile(g_player.ship_x, g_player.ship_y, aim + 0.12f, 220.0f, true, false, dmg);
        }
        g_cannon_cd = 0.65f - g_player.skill_seafaring * 0.06f;
        if (g_cannon_cd < 0.25f) g_cannon_cd = 0.25f;
        audio_play(SFX_CANNON);
    }

    /* RARE Random Encounters: 6% chance every 4 seconds (max 3 active) */
    g_spawn_timer -= dt;
    if (g_spawn_timer <= 0.0f) {
        g_spawn_timer = 4.0f;
        int active_cnt = 0;
        bool has_boss = false;
        for (int i = 0; i < MAX_ENEMIES; i++) {
            if (g_enemies[i].active) {
                active_cnt++;
                if (g_enemies[i].is_boss) has_boss = true;
            }
        }
        if (g_player.story_chapter == 4 && !has_boss) {
            float dx = g_player.ship_x - 1670.0f, dy = g_player.ship_y - 1660.0f;
            if (dx * dx + dy * dy < 320.0f * 320.0f) {
                spawn_enemy_ship(true);
                show_toast("THE DREAD SOVEREIGN APPEARS!");
            }
        }
        if (active_cnt < 3 && (rand() % 100) < 6) {
            spawn_enemy_ship(false);
            show_toast("SAIL HO! A SHIP SPOTTED ON THE HORIZON!");
        }
    }

    for (int i = 0; i < MAX_ENEMIES; i++) {
        EnemyShip *e = &g_enemies[i];
        if (!e->active) continue;
        float dx = g_player.ship_x - e->x;
        float dy = g_player.ship_y - e->y;
        float dist = sqrtf(dx * dx + dy * dy);
        if (dist > 560.0f && !e->is_boss) { e->active = false; continue; }

        bool hostile = true;
        if (e->faction == FACTION_MARINE && g_player.is_corsair && g_player.bounty == 0 && !e->is_boss) {
            hostile = false;
        }

        if (hostile && dist < 240.0f) {
            float target_ang = atan2f(dy, dx);
            e->angle = target_ang;
            if (dist > 85.0f) {
                e->x += cosf(e->angle) * e->speed * dt;
                e->y += sinf(e->angle) * e->speed * dt;
            }
            e->fire_cooldown -= dt;
            if (e->fire_cooldown <= 0.0f && dist < 190.0f) {
                fire_projectile(e->x, e->y, target_ang, 155.0f, false, false, e->is_boss ? 18 : 10);
                e->fire_cooldown = e->is_boss ? 1.4f : 2.3f;
                audio_play(SFX_CANNON);
            }
        } else {
            e->x += cosf(e->angle) * (e->speed * 0.6f) * dt;
            e->y += sinf(e->angle) * (e->speed * 0.6f) * dt;
        }
    }

    for (int i = 0; i < MAX_PROJECTILES; i++) {
        Projectile *p = &g_projs[i];
        if (!p->active || p->is_land) continue;
        p->x += p->vx * dt; p->y += p->vy * dt; p->life -= dt;
        if (p->life <= 0.0f) { p->active = false; continue; }

        if (p->from_player) {
            for (int k = 0; k < MAX_ENEMIES; k++) {
                EnemyShip *e = &g_enemies[k];
                if (!e->active) continue;
                float dx = p->x - e->x, dy = p->y - e->y;
                if (dx * dx + dy * dy < 24.0f * 24.0f) {
                    e->hp -= p->damage;
                    p->active = false;
                    audio_play(SFX_HIT);
                    if (e->hp <= 0) {
                        e->active = false;
                        g_player.unsold_booty += e->booty_drop;
                        world_add_xp(50);
                        if (e->faction == FACTION_MARINE) {
                            g_player.bounty += e->bounty_value * 2;
                            g_player.is_corsair = false;
                        } else if (!g_player.is_corsair) {
                            g_player.bounty += e->bounty_value;
                        } else {
                            g_player.gold += e->bounty_value;
                        }
                        update_quest_progress(0, -1);
                        if (e->is_boss) check_story_progress(7, true);
                        else show_toast("SHIP SUNK! LOOTED BOOTY!");
                    }
                    break;
                }
            }
        } else {
            float dx = p->x - g_player.ship_x, dy = p->y - g_player.ship_y;
            if (dx * dx + dy * dy < 18.0f * 18.0f) {
                g_player.ship_hp -= p->damage;
                p->active = false;
                audio_play(SFX_HIT);
                if (g_player.ship_hp <= 0) {
                    int resp = (g_player.home_base_island >= 0) ? g_player.home_base_island : 0;
                    g_player.ship_x = g_islands[resp].x;
                    g_player.ship_y = g_islands[resp].y + g_islands[resp].radius + 26.0f;
                    g_player.ship_hp = g_player.ship_max_hp;
                    show_toast("SHIP REPAIRED AT HARBOR! BOOTY KEPT!");
                }
            }
        }
    }

    if (g_in.pressed[BTN_SELECT]) g_state = STATE_WORLD_MAP;
    if (g_in.pressed[BTN_START])  { g_menu_idx = 0; g_state = STATE_QUEST_LOG; }
}

static void update_on_foot(float dt) {
    float turn = g_in.axis_x;
    if (g_in.held[BTN_LEFT])  turn = -1.0f;
    if (g_in.held[BTN_RIGHT]) turn = 1.0f;

    float fwd = -g_in.axis_y;
    if (g_in.held[BTN_UP])   fwd = 1.0f;
    if (g_in.held[BTN_DOWN]) fwd = -0.7f;

    g_player.foot_angle += turn * 2.6f * dt;
    g_player.foot_x += cosf(g_player.foot_angle) * fwd * 75.0f * dt;
    g_player.foot_y += sinf(g_player.foot_angle) * fwd * 75.0f * dt;

    if (g_player.foot_x < -105.0f) g_player.foot_x = -105.0f;
    if (g_player.foot_x >  105.0f) g_player.foot_x =  105.0f;
    if (g_player.foot_y < -105.0f) g_player.foot_y = -105.0f;
    if (g_player.foot_y >  105.0f) g_player.foot_y =  105.0f;

    if (g_sword_cd > 0) g_sword_cd -= dt;
    if (g_gun_cd > 0)   g_gun_cd -= dt;
    if (g_sword_anim > 0) g_sword_anim -= dt;

    /* Sword Slash (CROSS) */
    if (g_in.pressed[BTN_CROSS] && g_sword_cd <= 0.0f) {
        g_sword_cd = 0.35f;
        g_sword_anim = 0.20f;
        audio_play(SFX_SWORD);
        int dmg = 24 + g_player.sword_tier * 12 + g_player.upg_weapons * 6
                  + g_player.skill_swashbuckler * 6 + (g_player.trait_idx == 1 ? 8 : 0);
        for (int i = 0; i < MAX_LAND_FOES; i++) {
            if (!g_foes[i].active) continue;
            float dx = g_foes[i].x - g_player.foot_x, dy = g_foes[i].y - g_player.foot_y;
            if (dx * dx + dy * dy < 32.0f * 32.0f) {
                g_foes[i].hp -= dmg;
                audio_play(SFX_HIT);
                if (g_foes[i].hp <= 0) {
                    g_foes[i].active = false;
                    g_player.gold += 35;
                    g_player.unsold_booty += 45;
                    world_add_xp(30);
                    audio_play(SFX_COIN);
                    show_toast("NPC DEFEATED! LOOTED +35G & +45 BOOTY!");
                }
            }
        }
    }

    /* Flintlock / Blunderbuss (CIRCLE) */
    if (g_in.pressed[BTN_CIRCLE] && g_gun_cd <= 0.0f) {
        g_gun_cd = 0.70f;
        audio_play(SFX_FLINTLOCK);
        int dmg = 30 + g_player.gun_tier * 14 + g_player.upg_weapons * 7;
        fire_projectile(g_player.foot_x, g_player.foot_y, g_player.foot_angle, 220.0f, true, true, dmg);
        if (g_player.gun_tier == 2) {
            fire_projectile(g_player.foot_x, g_player.foot_y, g_player.foot_angle - 0.18f, 200.0f, true, true, dmg / 2);
            fire_projectile(g_player.foot_x, g_player.foot_y, g_player.foot_angle + 0.18f, 200.0f, true, true, dmg / 2);
        }
    }

    /* Shovel: Dig up Booty, Loot Village, or Bury Unsold Booty (SQUARE) */
    if (g_in.pressed[BTN_SQUARE]) {
        bool acted = false;
        for (int i = 0; i < MAX_BURIED_BOOTY; i++) {
            if (!g_buried[i].active || g_buried[i].island_id != g_player.docked_island) continue;
            float dx = g_buried[i].x - g_player.foot_x, dy = g_buried[i].y - g_player.foot_y;
            if (dx * dx + dy * dy < 28.0f * 28.0f) {
                g_player.unsold_booty += g_buried[i].value;
                g_buried[i].active = false;
                audio_play(SFX_COIN);
                show_toast("DUG UP BURIED BOOTY!");
                update_quest_progress(1, g_player.docked_island);
                world_save_game();
                acted = true;
                break;
            }
        }
        Island *isl = &g_islands[g_player.docked_island];
        if (!acted && isl->has_village && !g_village_raided_this_visit) {
            float dx = 45.0f - g_player.foot_x, dy = -55.0f - g_player.foot_y;
            if (dx * dx + dy * dy < 38.0f * 38.0f) {
                int loot = 140 + isl->danger * 55 + g_player.skill_infamy * 25;
                g_player.unsold_booty += loot;
                g_player.bounty += 85 + isl->danger * 20;
                g_player.is_corsair = false;
                g_village_raided_this_visit = true;
                world_add_xp(55);
                audio_play(SFX_COIN);
                show_toast("VILLAGE LOOTED! +BOOTY (+BOUNTY)");
                update_quest_progress(2, g_player.docked_island);
                world_save_game();
                acted = true;
            }
        }
        if (!acted && g_player.unsold_booty > 0) {
            for (int i = 0; i < MAX_BURIED_BOOTY; i++) {
                if (!g_buried[i].active) {
                    g_buried[i].active = true;
                    g_buried[i].island_id = g_player.docked_island;
                    g_buried[i].x = g_player.foot_x;
                    g_buried[i].y = g_player.foot_y;
                    g_buried[i].value = g_player.unsold_booty;
                    g_player.unsold_booty = 0;
                    audio_play(SFX_DIG);
                    show_toast("BOOTY SAFELY BURIED IN HOLE! SAVED!");
                    world_save_game();
                    break;
                }
            }
        } else if (!acted) {
            show_toast("NO BOOTY TO BURY OR DIG HERE");
        }
    }

    /* Build / Use Base on Foot (R trigger on small islands) */
    if (g_in.pressed[BTN_R] && !g_islands[g_player.docked_island].is_major) {
        settle_or_use_base(g_player.docked_island);
    }

    /* Update Killable Land NPCs */
    for (int i = 0; i < MAX_LAND_FOES; i++) {
        LandFoe *f = &g_foes[i];
        if (!f->active) continue;
        float dx = g_player.foot_x - f->x, dy = g_player.foot_y - f->y;
        float dist = sqrtf(dx * dx + dy * dy);
        if (dist < 110.0f && dist > 14.0f) {
            f->x += (dx / dist) * 32.0f * dt;
            f->y += (dy / dist) * 32.0f * dt;
        }
        f->attack_cd -= dt;
        if (dist <= 16.0f && f->attack_cd <= 0.0f) {
            int dmg = 10 - g_player.outfit_tier * 2;
            if (dmg < 3) dmg = 3;
            g_player.hp -= dmg;
            f->attack_cd = 1.1f;
            audio_play(SFX_HIT);
            if (g_player.hp <= 0) {
                g_player.hp = g_player.max_hp;
                g_player.docked_island = -1;
                g_state = STATE_SAILING;
                show_toast("RETREATED TO SHIP! BOOTY KEPT!");
                return;
            }
        }
    }

    /* Update Land Bullets */
    for (int i = 0; i < MAX_PROJECTILES; i++) {
        Projectile *p = &g_projs[i];
        if (!p->active || !p->is_land) continue;
        p->x += p->vx * dt; p->y += p->vy * dt; p->life -= dt;
        if (p->life <= 0) { p->active = false; continue; }
        for (int k = 0; k < MAX_LAND_FOES; k++) {
            if (!g_foes[k].active) continue;
            float dx = p->x - g_foes[k].x, dy = p->y - g_foes[k].y;
            if (dx * dx + dy * dy < 14.0f * 14.0f) {
                g_foes[k].hp -= p->damage;
                p->active = false;
                audio_play(SFX_HIT);
                if (g_foes[k].hp <= 0) {
                    g_foes[k].active = false;
                    g_player.gold += 35;
                    g_player.unsold_booty += 45;
                    world_add_xp(30);
                    audio_play(SFX_COIN);
                    show_toast("NPC DEFEATED! LOOTED +35G & +45 BOOTY!");
                }
                break;
            }
        }
    }

    /* Return to Ship (TRIANGLE) */
    if (g_in.pressed[BTN_TRIANGLE]) {
        g_player.docked_island = -1;
        g_state = STATE_SAILING;
        world_save_game();
    }
}

static void update_port_menu(void) {
    Island *isl = &g_islands[g_player.docked_island];
    int max_tabs = isl->has_corsair_hub ? 6 : 5;
    if (g_in.pressed[BTN_L]) { g_port_tab = (g_port_tab + max_tabs - 1) % max_tabs; g_menu_idx = 0; }
    if (g_in.pressed[BTN_R]) { g_port_tab = (g_port_tab + 1) % max_tabs; g_menu_idx = 0; }
    if (g_in.pressed[BTN_UP])   g_menu_idx = (g_menu_idx + 2) % 3;
    if (g_in.pressed[BTN_DOWN]) g_menu_idx = (g_menu_idx + 1) % 3;

    if (g_in.pressed[BTN_CIRCLE]) {
        g_player.docked_island = -1;
        g_state = STATE_SAILING;
        world_save_game();
        return;
    }

    if (g_in.pressed[BTN_CROSS]) {
        if (g_port_tab == 0) {
            if (g_menu_idx == 0) {
                if (g_player.unsold_booty > 0) {
                    int bonus = g_player.unsold_booty * (g_player.skill_infamy * 10 + (g_player.trait_idx == 2 ? 15 : 0)) / 100;
                    g_player.gold += g_player.unsold_booty + bonus;
                    world_add_xp(g_player.unsold_booty / 4);
                    g_player.unsold_booty = 0;
                    audio_play(SFX_COIN);
                    show_toast("SOLD ALL BOOTY FOR GOLD!");
                    world_save_game();
                } else show_toast("NO UNSOLD BOOTY TO SELL");
            } else if (g_menu_idx == 1) {
                if (g_player.gold >= 50) {
                    g_player.gold -= 50;
                    g_player.ship_hp = g_player.ship_max_hp;
                    g_player.hp = g_player.max_hp;
                    audio_play(SFX_COIN);
                    show_toast("SHIP & CREW FULLY REPAIRED!");
                } else show_toast("NEED 50G TO REPAIR");
            } else {
                update_quest_progress(3, g_player.docked_island);
                world_refresh_quests();
                show_toast("SIDEQUESTS CHECKED & REFRESHED!");
            }
        } else if (g_port_tab == 1) {
            int costs[3] = { 0, 450, 950 };
            if (g_menu_idx > g_player.ship_class && g_player.gold >= costs[g_menu_idx]) {
                g_player.gold -= costs[g_menu_idx];
                g_player.ship_class = g_menu_idx;
                g_player.ship_max_hp = 120 + g_player.ship_class * 60 + g_player.upg_hull * 20;
                g_player.ship_hp = g_player.ship_max_hp;
                audio_play(SFX_LEVELUP);
                show_toast("NEW SHIP PURCHASED!");
                world_save_game();
            } else show_toast("ALREADY OWNED OR NEED MORE GOLD");
        } else if (g_port_tab == 2) {
            int cost = 200 + g_menu_idx * 250;
            if (g_menu_idx == 0 && g_player.sword_tier < 2 && g_player.gold >= 220) {
                g_player.gold -= 220; g_player.sword_tier++;
                audio_play(SFX_COIN); show_toast("BETTER SWORD EQUIPPED!");
            } else if (g_menu_idx == 1 && g_player.gun_tier < 2 && g_player.gold >= 260) {
                g_player.gold -= 260; g_player.gun_tier++;
                audio_play(SFX_COIN); show_toast("BETTER FIREARM EQUIPPED!");
            } else if (g_menu_idx == 2 && g_player.gold >= cost) {
                g_player.gold -= cost; g_player.upg_weapons++;
                audio_play(SFX_COIN); show_toast("WEAPONS SHARPENED!");
            } else show_toast("MAXED OR NEED MORE GOLD");
            world_save_game();
        } else if (g_port_tab == 3) {
            int costs[3] = { 0, 180, 420 };
            if (g_menu_idx > g_player.outfit_tier && g_player.gold >= costs[g_menu_idx]) {
                g_player.gold -= costs[g_menu_idx];
                g_player.outfit_tier = g_menu_idx;
                g_player.max_hp += 20; g_player.hp = g_player.max_hp;
                audio_play(SFX_COIN); show_toast("NEW PIRATE OUTFIT EQUIPPED!");
                world_save_game();
            } else show_toast("ALREADY OWNED OR NEED MORE GOLD");
        } else if (g_port_tab == 4) {
            if (g_menu_idx == 0 && g_player.upg_hull < 5 && g_player.gold >= 160) {
                g_player.gold -= 160; g_player.upg_hull++;
                g_player.ship_max_hp += 25; g_player.ship_hp = g_player.ship_max_hp;
                audio_play(SFX_LEVELUP); show_toast("HULL PLATING UPGRADED!");
            } else if (g_menu_idx == 1 && g_player.upg_sails < 5 && g_player.gold >= 160) {
                g_player.gold -= 160; g_player.upg_sails++;
                audio_play(SFX_LEVELUP); show_toast("SAILS UPGRADED!");
            } else if (g_menu_idx == 2 && g_player.upg_cannons < 5 && g_player.gold >= 180) {
                g_player.gold -= 180; g_player.upg_cannons++;
                audio_play(SFX_LEVELUP); show_toast("CANNONS UPGRADED!");
            } else show_toast("MAX LEVEL OR NEED MORE GOLD");
            world_save_game();
        } else if (g_port_tab == 5) {
            if (g_menu_idx == 0) {
                if (g_player.bounty > 0 && g_player.gold >= g_player.bounty) {
                    g_player.gold -= g_player.bounty;
                    g_player.bounty = 0;
                    audio_play(SFX_COIN); show_toast("BOUNTY PAID IN FULL!");
                    world_save_game();
                } else show_toast("NO BOUNTY OR NOT ENOUGH GOLD");
            } else if (g_menu_idx == 1) {
                if (g_player.bounty == 0 && !g_player.is_corsair && g_player.gold >= 150) {
                    g_player.gold -= 150;
                    g_player.is_corsair = true;
                    audio_play(SFX_LEVELUP); show_toast("YOU ARE NOW A LICENSED CORSAIR!");
                    world_save_game();
                } else show_toast("PAY BOUNTY FIRST & NEED 150G FEE");
            }
        }
    }
}

static void render_sailing_3d(SDL_Renderer *ren) {
    RegionId reg = world_get_region(g_player.ship_x, g_player.ship_y);

    /* Third-person 3D camera behind and above the player's ship */
    Camera3D cam;
    cam.x = g_player.ship_x - cosf(g_player.ship_angle) * 52.0f;
    cam.y = g_player.ship_y - sinf(g_player.ship_angle) * 52.0f;
    cam.z = 26.0f;
    cam.yaw = g_player.ship_angle;
    cam.pitch = -0.22f;
    cam.fov = 260.0f;

    r3d_draw_ocean_and_sky(ren, &cam, reg);
    r3d_begin_frame(&cam);

    /* Add 3D Islands */
    int near_isl = -1;
    for (int i = 0; i < MAX_ISLANDS; i++) {
        r3d_add_island(&g_islands[i]);
        float dx = g_player.ship_x - g_islands[i].x, dy = g_player.ship_y - g_islands[i].y;
        if (sqrtf(dx * dx + dy * dy) < g_islands[i].radius + 26.0f) near_isl = i;
    }

    /* Add 3D Enemy Ships */
    for (int i = 0; i < MAX_ENEMIES; i++) {
        if (!g_enemies[i].active) continue;
        SDL_Color hull = (g_enemies[i].faction == FACTION_MARINE) ? (SDL_Color){45, 70, 140, 255}
                       : ((g_enemies[i].faction == FACTION_CORSAIR) ? (SDL_Color){165, 130, 40, 255}
                                                                    : (SDL_Color){95, 35, 35, 255});
        SDL_Color sail = g_enemies[i].is_boss ? (SDL_Color){220, 40, 40, 255} : (SDL_Color){230, 225, 210, 255};
        r3d_add_ship(g_enemies[i].x, g_enemies[i].y, 0.0f, g_enemies[i].angle,
                     g_enemies[i].is_boss ? 1.5f : 1.0f, hull, sail, g_enemies[i].is_boss ? 2 : 0);
    }

    /* Add 3D Player Ship */
    SDL_Color p_hull = {128, 78, 40, 255};
    SDL_Color p_sail = g_player.is_corsair ? (SDL_Color){175, 215, 255, 255} : (SDL_Color){248, 240, 220, 255};
    r3d_add_ship(g_player.ship_x, g_player.ship_y, 0.0f, g_player.ship_angle, 1.0f, p_hull, p_sail, g_player.ship_class);

    /* Add 3D Cannonballs */
    for (int i = 0; i < MAX_PROJECTILES; i++) {
        if (!g_projs[i].active || g_projs[i].is_land) continue;
        r3d_push_box((Vec3){g_projs[i].x, g_projs[i].y, 6.0f}, 3.0f, 3.0f, 3.0f, 0.0f, (SDL_Color){25, 25, 25, 255});
    }

    r3d_flush(ren);

    /* Floating 3D-Projected Health Bars above Enemy Ships */
    for (int i = 0; i < MAX_ENEMIES; i++) {
        if (!g_enemies[i].active) continue;
        float sx, sy, sz;
        if (r3d_project_point(&cam, (Vec3){g_enemies[i].x, g_enemies[i].y, 28.0f}, &sx, &sy, &sz)) {
            r3d_draw_health_bar(ren, (int)sx - 18, (int)sy - 6, 36, 5, g_enemies[i].hp, g_enemies[i].max_hp);
        }
    }

    /* Top HUD Bar + Player Ship Health Bar */
    SDL_Rect topbar = {0, 0, SCREEN_W, 28};
    SDL_SetRenderDrawColor(ren, 12, 22, 32, 230);
    SDL_RenderFillRect(ren, &topbar);

    draw_text(ren, 6, 5, "SHIP HP", 1, 240, 240, 240);
    r3d_draw_health_bar(ren, 54, 4, 84, 8, g_player.ship_hp, g_player.ship_max_hp);

    char hud[96], grid[4];
    world_grid_coord(g_player.ship_x, g_player.ship_y, grid);
    snprintf(hud, sizeof(hud), "GOLD:%d  BOOTY:%d  BNTY:%d  LV:%d [%s]",
             g_player.gold, g_player.unsold_booty, g_player.bounty, g_player.level, grid);
    draw_text(ren, 148, 5, hud, 1, 248, 228, 160);
    draw_text(ren, 6, 17, world_region_name(reg), 1, 150, 210, 230);
    draw_text(ren, 270, 17, g_player.is_corsair ? "ROLE: CORSAIR" : "ROLE: PIRATE", 1,
              g_player.is_corsair ? 120 : 240, g_player.is_corsair ? 210 : 120, 110);

    if (near_isl >= 0) {
        SDL_Rect box = {16, SCREEN_H - 36, SCREEN_W - 32, 28};
        SDL_SetRenderDrawColor(ren, 16, 26, 36, 230);
        SDL_RenderFillRect(ren, &box);
        char prompt[96];
        if (g_islands[near_isl].is_major) {
            snprintf(prompt, sizeof(prompt), "%s: [X] GET OFF BOAT   [^] DOCK SHOPS", g_islands[near_isl].name);
        } else {
            snprintf(prompt, sizeof(prompt), "%s: [X] GET OFF BOAT   [^] %s",
                     g_islands[near_isl].name,
                     g_islands[near_isl].base_settled ? "USE BASE" : "BUILD BASE (300G)");
        }
        draw_text(ren, 24, SCREEN_H - 26, prompt, 1, 255, 235, 130);
    } else {
        draw_text(ren, 8, SCREEN_H - 12, "[R/L] CANNON  [SEL] MAP  [START] QUESTS/SKILLS", 1, 210, 225, 235);
    }
}

static void render_on_foot_3d(SDL_Renderer *ren) {
    Island *isl = &g_islands[g_player.docked_island];

    /* Third-person 3D camera behind the pirate */
    Camera3D cam;
    cam.x = g_player.foot_x - cosf(g_player.foot_angle) * 42.0f;
    cam.y = g_player.foot_y - sinf(g_player.foot_angle) * 42.0f;
    cam.z = 22.0f;
    cam.yaw = g_player.foot_angle;
    cam.pitch = -0.24f;
    cam.fov = 260.0f;

    r3d_draw_ocean_and_sky(ren, &cam, isl->region);
    r3d_begin_frame(&cam);

    /* 3D Island Ground (Sand Beach + Grass/Volcanic Center) */
    SDL_Color sand  = (isl->region == REGION_SE) ? (SDL_Color){92, 84, 88, 255}  : (SDL_Color){224, 198, 138, 255};
    SDL_Color grass = (isl->region == REGION_SE) ? (SDL_Color){68, 56, 60, 255}  : (SDL_Color){92, 148, 66, 255};
    r3d_push_quad((Vec3){-125, -125, 0}, (Vec3){125, -125, 0}, (Vec3){125, 125, 0}, (Vec3){-125, 125, 0}, sand);
    r3d_push_quad((Vec3){-88, -88, 0.5f}, (Vec3){88, -88, 0.5f}, (Vec3){88, 88, 0.5f}, (Vec3){-88, 88, 0.5f}, grass);

    /* Docked Player Boat visible at the South Beach! */
    r3d_add_ship(0.0f, 135.0f, 0.0f, 0.0f, 0.9f, (SDL_Color){128, 78, 40, 255}, (SDL_Color){248, 240, 220, 255}, g_player.ship_class);

    /* Palm Trees */
    r3d_add_palm(-70.0f, -60.0f, 0.5f);
    r3d_add_palm( 75.0f,  45.0f, 0.5f);
    r3d_add_palm(-65.0f,  55.0f, 0.5f);

    /* Village Building & Loot Chest on Major Islands */
    if (isl->has_village) {
        r3d_add_house(45.0f, -65.0f, 0.5f, 0.0f, (SDL_Color){215, 200, 175, 255}, (SDL_Color){165, 52, 42, 255});
        if (!g_village_raided_this_visit) {
            r3d_push_box((Vec3){45.0f, -50.0f, 3.0f}, 7.0f, 5.0f, 5.0f, 0.0f, (SDL_Color){240, 190, 45, 255});
        }
    }

    /* Settled 3D Pirate Base Fort on Small Islands */
    if (isl->base_settled) {
        r3d_add_house(-40.0f, -40.0f, 0.5f, 0.3f, (SDL_Color){125, 86, 52, 255}, (SDL_Color){16, 185, 129, 255});
    }

    /* Buried Booty Dirt Mounds with Red Markers */
    for (int i = 0; i < MAX_BURIED_BOOTY; i++) {
        if (g_buried[i].active && g_buried[i].island_id == g_player.docked_island) {
            r3d_push_box((Vec3){g_buried[i].x, g_buried[i].y, 1.2f}, 8.0f, 8.0f, 2.0f, 0.78f, (SDL_Color){135, 88, 48, 255});
            r3d_push_box((Vec3){g_buried[i].x, g_buried[i].y, 2.6f}, 4.0f, 4.0f, 1.5f, 0.78f, (SDL_Color){225, 45, 45, 255});
        }
    }

    /* Killable 3D NPCs */
    for (int i = 0; i < MAX_LAND_FOES; i++) {
        if (!g_foes[i].active) continue;
        float yaw = atan2f(g_player.foot_y - g_foes[i].y, g_player.foot_x - g_foes[i].x);
        SDL_Color coat = g_foes[i].is_guard ? (SDL_Color){38, 65, 165, 255} : (SDL_Color){165, 42, 42, 255};
        r3d_add_pirate(g_foes[i].x, g_foes[i].y, 0.5f, yaw, (SDL_Color){220, 175, 135, 255}, coat, (SDL_Color){35, 35, 40, 255}, false);
    }

    /* 3D Player Pirate */
    r3d_add_pirate(g_player.foot_x, g_player.foot_y, 0.5f, g_player.foot_angle,
                   SKIN_COLS[g_player.skin_idx], COAT_COLS[g_player.coat_idx], HAT_COLS[g_player.hat_idx], g_sword_anim > 0.0f);

    /* Flintlock Bullets */
    for (int i = 0; i < MAX_PROJECTILES; i++) {
        if (!g_projs[i].active || !g_projs[i].is_land) continue;
        r3d_push_box((Vec3){g_projs[i].x, g_projs[i].y, 6.0f}, 2.0f, 2.0f, 2.0f, 0.0f, (SDL_Color){255, 235, 110, 255});
    }

    r3d_flush(ren);

    /* Floating Health Bars above Killable NPCs */
    for (int i = 0; i < MAX_LAND_FOES; i++) {
        if (!g_foes[i].active) continue;
        float sx, sy, sz;
        if (r3d_project_point(&cam, (Vec3){g_foes[i].x, g_foes[i].y, 16.0f}, &sx, &sy, &sz)) {
            r3d_draw_health_bar(ren, (int)sx - 14, (int)sy - 4, 28, 4, g_foes[i].hp, g_foes[i].max_hp);
        }
    }

    /* Top HUD + Player Health Bar */
    SDL_Rect top = {0, 0, SCREEN_W, 22};
    SDL_SetRenderDrawColor(ren, 12, 22, 32, 230);
    SDL_RenderFillRect(ren, &top);
    draw_text(ren, 6, 7, "HP", 1, 240, 240, 240);
    r3d_draw_health_bar(ren, 24, 6, 78, 8, g_player.hp, g_player.max_hp);

    char h[96];
    snprintf(h, sizeof(h), "%s | BOOTY:%d | GOLD:%d", isl->name, g_player.unsold_booty, g_player.gold);
    draw_text(ren, 112, 7, h, 1, 250, 230, 150);

    if (isl->is_major) {
        draw_text(ren, 6, SCREEN_H - 12, "[X] SWORD  [O] GUN  [[]] BURY/DIG/LOOT  [^] BOAT", 1, 245, 245, 245);
    } else {
        draw_text(ren, 6, SCREEN_H - 12, "[X] SWORD [O] GUN [[]] BURY/DIG [R] BASE [^] BOAT", 1, 245, 245, 245);
    }
}

static void render_world_map(SDL_Renderer *ren) {
    SDL_SetRenderDrawColor(ren, 12, 24, 38, 255);
    SDL_RenderClear(ren);

    int mx = 110, my = 12, mw = 248, mh = 248;
    SDL_Rect r0 = {mx, my, mw/2, mh/2};           SDL_SetRenderDrawColor(ren, 31, 138, 150, 255); SDL_RenderFillRect(ren, &r0);
    SDL_Rect r1 = {mx+mw/2, my, mw/2, mh/2};      SDL_SetRenderDrawColor(ren, 29, 93, 143, 255);  SDL_RenderFillRect(ren, &r1);
    SDL_Rect r2 = {mx, my+mh/2, mw/2, mh/2};      SDL_SetRenderDrawColor(ren, 28, 109, 107, 255); SDL_RenderFillRect(ren, &r2);
    SDL_Rect r3 = {mx+mw/2, my+mh/2, mw/2, mh/2}; SDL_SetRenderDrawColor(ren, 54, 59, 82, 255);   SDL_RenderFillRect(ren, &r3);

    SDL_SetRenderDrawColor(ren, 255, 255, 255, 60);
    for (int i = 0; i <= 8; i++) {
        SDL_RenderDrawLine(ren, mx + i * (mw / 8), my, mx + i * (mw / 8), my + mh);
        SDL_RenderDrawLine(ren, mx, my + i * (mh / 8), mx + mw, my + i * (mh / 8));
    }

    for (int i = 0; i < MAX_ISLANDS; i++) {
        int ix = mx + (int)(g_islands[i].x / WORLD_SIZE * mw);
        int iy = my + (int)(g_islands[i].y / WORLD_SIZE * mh);
        int sz = g_islands[i].is_major ? 7 : 4;
        SDL_Rect ir = {ix - sz/2, iy - sz/2, sz, sz};
        if (g_islands[i].base_settled) SDL_SetRenderDrawColor(ren, 16, 185, 129, 255);
        else if (g_islands[i].is_major) SDL_SetRenderDrawColor(ren, 240, 200, 90, 255);
        else SDL_SetRenderDrawColor(ren, 135, 190, 105, 255);
        SDL_RenderFillRect(ren, &ir);
    }

    SDL_SetRenderDrawColor(ren, 235, 55, 55, 255);
    for (int i = 0; i < MAX_BURIED_BOOTY; i++) {
        if (!g_buried[i].active) continue;
        Island *isl = &g_islands[g_buried[i].island_id];
        int bx = mx + (int)(isl->x / WORLD_SIZE * mw);
        int by = my + (int)(isl->y / WORLD_SIZE * mh);
        SDL_Rect br = {bx - 2, by - 2, 4, 4};
        SDL_RenderFillRect(ren, &br);
    }

    int px = mx + (int)(g_player.ship_x / WORLD_SIZE * mw);
    int py = my + (int)(g_player.ship_y / WORLD_SIZE * mh);
    SDL_Rect pr = {px - 3, py - 3, 6, 6};
    SDL_SetRenderDrawColor(ren, 255, 255, 255, 255);
    SDL_RenderFillRect(ren, &pr);

    draw_text(ren, 8, 16, "SHATTERED", 1, 246, 210, 120);
    draw_text(ren, 8, 28, "REACHES", 1, 246, 210, 120);
    draw_text(ren, 8, 52, "GOLD: MAJOR", 1, 240, 200, 90);
    draw_text(ren, 8, 66, "GRN:  BASE", 1, 16, 185, 129);
    draw_text(ren, 8, 80, "RED:  BOOTY", 1, 235, 55, 55);
    draw_text(ren, 8, 94, "WHT:  YOU", 1, 255, 255, 255);
    draw_text(ren, 8, 244, "[SEL/O] BACK", 1, 210, 220, 230);
}

static void render_port_menu(SDL_Renderer *ren) {
    Island *isl = &g_islands[g_player.docked_island];
    SDL_SetRenderDrawColor(ren, 26, 20, 14, 255);
    SDL_RenderClear(ren);

    static const char *tabs[6] = { "HARBOR", "SHIPYARD", "ARMORY", "CLOTHIER", "UPGRADES", "CORSAIR" };
    char title[64];
    snprintf(title, sizeof(title), "%s - %s  (GOLD: %d)", isl->name, tabs[g_port_tab], g_player.gold);
    draw_text(ren, 16, 16, title, 1, 250, 220, 120);
    draw_text(ren, 16, 32, "[L/R] SWITCH SHOP   [X] BUY/ACT   [O] SAIL", 1, 185, 175, 155);

    const char *items[3] = { "", "", "" };
    if (g_port_tab == 0) {
        items[0] = "SELL ALL UNSOLD BOOTY";
        items[1] = "REPAIR SHIP & HEAL CREW (50G)";
        items[2] = "COMPLETE / REFRESH SIDEQUESTS";
    } else if (g_port_tab == 1) {
        items[0] = "SLOOP (STARTER)";
        items[1] = "BRIGANTINE (450G - 2 CANNONS)";
        items[2] = "GALLEON (950G - HEAVY HULL)";
    } else if (g_port_tab == 2) {
        items[0] = "UPGRADE SWORD TIER (220G)";
        items[1] = "UPGRADE FIREARM TIER (260G)";
        items[2] = "SHARPEN WEAPONS +DMG (200G+)";
    } else if (g_port_tab == 3) {
        items[0] = "DECKHAND RAGS (STARTER)";
        items[1] = "BUCCANEER COAT (180G +20 HP)";
        items[2] = "ADMIRAL REGALIA (420G +ARMOR)";
    } else if (g_port_tab == 4) {
        items[0] = "HULL PLATING UPGRADE (160G)";
        items[1] = "SAILS SPEED UPGRADE (160G)";
        items[2] = "CANNON DAMAGE UPGRADE (180G)";
    } else {
        items[0] = "PAY OFF CURRENT BOUNTY";
        items[1] = "APPLY TO BECOME CORSAIR (150G)";
        items[2] = "(CORSAIRS ARE ALLIED WITH MARINES)";
    }

    for (int i = 0; i < 3; i++) {
        bool sel = (i == g_menu_idx);
        SDL_Rect row = {20, 68 + i * 44, SCREEN_W - 40, 34};
        SDL_SetRenderDrawColor(ren, sel ? 110 : 48, sel ? 78 : 38, sel ? 32 : 28, 255);
        SDL_RenderFillRect(ren, &row);
        draw_text(ren, 32, 80 + i * 44, items[i], 1, sel ? 255 : 220, sel ? 240 : 210, sel ? 150 : 190);
    }

    char stats[96];
    snprintf(stats, sizeof(stats), "UNSOLD BOOTY:%d  BOUNTY:%d  HULL:%d SAIL:%d CANN:%d",
             g_player.unsold_booty, g_player.bounty, g_player.upg_hull, g_player.upg_sails, g_player.upg_cannons);
    draw_text(ren, 16, 226, stats, 1, 210, 200, 175);
}

static void render_quest_and_skills(SDL_Renderer *ren) {
    SDL_SetRenderDrawColor(ren, 16, 24, 34, 255);
    SDL_RenderClear(ren);
    draw_text(ren, 14, 12, "LOGBOOK, STORY & SKILL TREES", 1, 250, 220, 120);
    draw_text(ren, 14, 28, world_story_objective(g_player.story_chapter), 1, 130, 230, 180);

    char sk[96];
    snprintf(sk, sizeof(sk), "LV:%d  XP:%d/%d  SKILL PTS:%d   [X] UPGRADE SKILL",
             g_player.level, g_player.xp, g_player.level * 100, g_player.skill_points);
    draw_text(ren, 14, 48, sk, 1, 255, 240, 160);

    const char *snames[3] = { "SEAFARING (SPEED/RELOAD)", "SWASHBUCKLER (DMG/HP)", "INFAMY & TRADE (+BOOTY)" };
    int svals[3] = { g_player.skill_seafaring, g_player.skill_swashbuckler, g_player.skill_infamy };
    for (int i = 0; i < 3; i++) {
        bool sel = (i == g_menu_idx);
        char line[64];
        snprintf(line, sizeof(line), "%s %s : LV %d/5", sel ? ">" : " ", snames[i], svals[i]);
        draw_text(ren, 16, 66 + i * 16, line, 1, sel ? 255 : 200, sel ? 235 : 210, sel ? 120 : 220);
    }

    draw_text(ren, 14, 126, "ACTIVE SIDEQUESTS (SAVED AUTOMATICALLY):", 1, 246, 195, 100);
    for (int i = 0; i < 4; i++) {
        char ql[80];
        snprintf(ql, sizeof(ql), "- %s (%d/%d) REWARD:%dG",
                 g_quests[i].title, g_quests[i].progress, g_quests[i].target_count, g_quests[i].reward_gold);
        draw_text(ren, 16, 142 + i * 16, ql, 1,
                  g_quests[i].completed ? 100 : 220, g_quests[i].completed ? 235 : 225, 200);
    }

    draw_text(ren, 14, 224, "[[]] SAVE GAME NOW   [O/START] RESUME SAILING", 1, 180, 220, 255);
}

int main(int argc, char *argv[]) {
    (void)argc; (void)argv;
    SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_JOYSTICK);
    SDL_Window *win = SDL_CreateWindow("The Shattered Reaches 3D",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, SCREEN_W, SCREEN_H, 0);
    SDL_Renderer *ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);

    SDL_Joystick *joy = (SDL_NumJoysticks() > 0) ? SDL_JoystickOpen(0) : NULL;
    audio_init();
    models_init();
    world_init_islands();

    bool running = true;
    Uint32 last_ticks = SDL_GetTicks();

    while (running) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_QUIT) running = false;
        }

        Uint32 now = SDL_GetTicks();
        float dt = (float)(now - last_ticks) / 1000.0f;
        if (dt > 0.05f) dt = 0.05f;
        last_ticks = now;

        read_input(joy);
        if (g_toast_timer > 0.0f) g_toast_timer -= dt;

        if (g_state == STATE_TITLE) {
            if (g_in.pressed[BTN_UP] || g_in.pressed[BTN_DOWN]) g_menu_idx = 1 - g_menu_idx;
            if (g_in.pressed[BTN_CROSS]) {
                if (g_menu_idx == 0 && world_has_save() && world_load_game()) {
                    g_state = STATE_SAILING;
                    show_toast("LOADED SAVED VOYAGE!");
                } else {
                    world_new_game();
                    g_menu_idx = 0;
                    g_state = STATE_CHAR_CREATE;
                }
            }
            SDL_SetRenderDrawColor(ren, 12, 24, 38, 255);
            SDL_RenderClear(ren);
            draw_text(ren, 44, 54, "THE SHATTERED REACHES 3D", 2, 246, 210, 115);
            draw_text(ren, 108, 86, "THIRD-PERSON PSP PIRATE SIM", 1, 180, 210, 230);
            draw_text(ren, 150, 138, g_menu_idx == 0 ? "> CONTINUE VOYAGE" : "  CONTINUE VOYAGE", 1,
                      world_has_save() ? 255 : 110, 240, 160);
            draw_text(ren, 150, 160, g_menu_idx == 1 ? "> NEW PIRATE CAPTAIN" : "  NEW PIRATE CAPTAIN", 1, 255, 240, 160);
            draw_text(ren, 96, 224, "PRESS [X] TO SELECT  -  28 ISLANDS", 1, 165, 190, 210);
        } else if (g_state == STATE_CHAR_CREATE) {
            if (g_in.pressed[BTN_UP])   g_menu_idx = (g_menu_idx + 4) % 5;
            if (g_in.pressed[BTN_DOWN]) g_menu_idx = (g_menu_idx + 1) % 5;
            if (g_in.pressed[BTN_LEFT] || g_in.pressed[BTN_RIGHT]) {
                int d = g_in.pressed[BTN_RIGHT] ? 1 : -1;
                if (g_menu_idx == 0) {
                    static int ni = 0; ni = (ni + 4 + d) % 4;
                    strncpy(g_player.name, NAME_PRESETS[ni], sizeof(g_player.name) - 1);
                } else if (g_menu_idx == 1) g_player.skin_idx  = (g_player.skin_idx + 4 + d) % 4;
                else if (g_menu_idx == 2)   g_player.coat_idx  = (g_player.coat_idx + 4 + d) % 4;
                else if (g_menu_idx == 3)   g_player.hat_idx   = (g_player.hat_idx + 4 + d) % 4;
                else if (g_menu_idx == 4)   g_player.trait_idx = (g_player.trait_idx + 3 + d) % 3;
                audio_play(SFX_COIN);
            }
            if (g_in.pressed[BTN_CROSS] || g_in.pressed[BTN_START]) {
                world_save_game();
                g_state = STATE_SAILING;
                show_toast("SET SAIL! FIND SHARD 1 AT EMERALD ATOLL!");
            }

            SDL_SetRenderDrawColor(ren, 22, 18, 14, 255);
            SDL_RenderClear(ren);
            draw_text(ren, 120, 20, "CREATE YOUR PIRATE CAPTAIN", 1, 250, 220, 120);
            char buf[64];
            snprintf(buf, sizeof(buf), "%s NAME:  %s", g_menu_idx==0?">":" ", g_player.name);
            draw_text(ren, 40, 66, buf, 1, 240, 230, 210);
            snprintf(buf, sizeof(buf), "%s SKIN:  STYLE %d", g_menu_idx==1?">":" ", g_player.skin_idx+1);
            draw_text(ren, 40, 90, buf, 1, 240, 230, 210);
            snprintf(buf, sizeof(buf), "%s COAT:  COLOR %d", g_menu_idx==2?">":" ", g_player.coat_idx+1);
            draw_text(ren, 40, 114, buf, 1, 240, 230, 210);
            snprintf(buf, sizeof(buf), "%s HAT:   STYLE %d", g_menu_idx==3?">":" ", g_player.hat_idx+1);
            draw_text(ren, 40, 138, buf, 1, 240, 230, 210);
            snprintf(buf, sizeof(buf), "%s TRAIT: %s", g_menu_idx==4?">":" ", TRAIT_NAMES[g_player.trait_idx]);
            draw_text(ren, 40, 162, buf, 1, 240, 230, 210);

            SDL_Rect pc = {340, 108, 36, 44};
            SDL_SetRenderDrawColor(ren, COAT_COLS[g_player.coat_idx].r, COAT_COLS[g_player.coat_idx].g, COAT_COLS[g_player.coat_idx].b, 255);
            SDL_RenderFillRect(ren, &pc);
            SDL_Rect ph = {346, 82, 24, 26};
            SDL_SetRenderDrawColor(ren, SKIN_COLS[g_player.skin_idx].r, SKIN_COLS[g_player.skin_idx].g, SKIN_COLS[g_player.skin_idx].b, 255);
            SDL_RenderFillRect(ren, &ph);
            SDL_Rect pt = {336, 68, 44, 16};
            SDL_SetRenderDrawColor(ren, HAT_COLS[g_player.hat_idx].r, HAT_COLS[g_player.hat_idx].g, HAT_COLS[g_player.hat_idx].b, 255);
            SDL_RenderFillRect(ren, &pt);

            draw_text(ren, 40, 224, "[LEFT/RIGHT] CHANGE   [X] SET SAIL!", 1, 140, 230, 180);
        } else if (g_state == STATE_SAILING) {
            update_sailing(dt);
            render_sailing_3d(ren);
        } else if (g_state == STATE_ON_FOOT) {
            update_on_foot(dt);
            render_on_foot_3d(ren);
        } else if (g_state == STATE_PORT_MENU) {
            update_port_menu();
            render_port_menu(ren);
        } else if (g_state == STATE_WORLD_MAP) {
            if (g_in.pressed[BTN_SELECT] || g_in.pressed[BTN_CIRCLE]) g_state = STATE_SAILING;
            render_world_map(ren);
        } else if (g_state == STATE_QUEST_LOG) {
            if (g_in.pressed[BTN_UP])   g_menu_idx = (g_menu_idx + 2) % 3;
            if (g_in.pressed[BTN_DOWN]) g_menu_idx = (g_menu_idx + 1) % 3;
            if (g_in.pressed[BTN_CROSS] && g_player.skill_points > 0) {
                if (g_menu_idx == 0 && g_player.skill_seafaring < 5) { g_player.skill_seafaring++; g_player.skill_points--; audio_play(SFX_LEVELUP); }
                else if (g_menu_idx == 1 && g_player.skill_swashbuckler < 5) { g_player.skill_swashbuckler++; g_player.skill_points--; g_player.max_hp += 15; audio_play(SFX_LEVELUP); }
                else if (g_menu_idx == 2 && g_player.skill_infamy < 5) { g_player.skill_infamy++; g_player.skill_points--; audio_play(SFX_LEVELUP); }
                world_save_game();
            }
            if (g_in.pressed[BTN_SQUARE]) {
                world_save_game();
                show_toast("GAME SAVED TO MEMORY STICK!");
            }
            if (g_in.pressed[BTN_CIRCLE] || g_in.pressed[BTN_START]) g_state = STATE_SAILING;
            render_quest_and_skills(ren);
        }

        if (g_toast_timer > 0.0f) {
            SDL_Rect tb = {30, 32, SCREEN_W - 60, 18};
            SDL_SetRenderDrawColor(ren, 146, 64, 14, 240);
            SDL_RenderFillRect(ren, &tb);
            draw_text(ren, 38, 37, g_toast, 1, 255, 245, 200);
        }

        SDL_RenderPresent(ren);
    }

    world_save_game();
    audio_shutdown();
    if (joy) SDL_JoystickClose(joy);
    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}
