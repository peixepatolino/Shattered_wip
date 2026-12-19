#include <pspkernel.h>
#include <pspctrl.h>
#include <pspdisplay.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#include "types.h"
#include "gfx3d.h"
#include "world.h"
#include "audio.h"

PSP_MODULE_INFO("ShatteredReaches3D", 0, 4, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);

static int g_running = 1;

static int exit_callback(int arg1, int arg2, void *common) {
    (void)arg1; (void)arg2; (void)common;
    g_running = 0;
    return 0;
}

static int callback_thread(SceSize args, void *argp) {
    (void)args; (void)argp;
    int cbid = sceKernelCreateCallback("Exit Callback", exit_callback, NULL);
    sceKernelRegisterExitCallback(cbid);
    sceKernelSleepThreadCB();
    return 0;
}

static void setup_callbacks(void) {
    int thid = sceKernelCreateThread("update_thread", callback_thread, 0x11, 0xFA0, 0, 0);
    if (thid >= 0) sceKernelStartThread(thid, 0, 0);
}

static GameState g_state = STATE_TITLE;
static GameState g_prev_state = STATE_TITLE;
static GameState g_shop_return_state = STATE_SAILING;
static int g_menu_idx = 0;
static int g_port_tab = 0;
static char g_toast[64] = "";
static float g_toast_timer = 0.0f;
static char g_dialog_speaker[28] = "";
static char g_dialog_text[96] = "";
static float g_dialog_timer = 0.0f;
static float g_time = 0.0f;
static float g_walk_phase = 0.0f;

static EnemyShip g_enemies[MAX_ENEMIES];
static Projectile g_projs[MAX_PROJECTILES];
static LandFoe g_foes[MAX_LAND_FOES];
static float g_cannon_cd = 0.0f;
static float g_sword_cd = 0.0f;
static float g_gun_cd = 0.0f;
static float g_sword_anim = 0.0f;
static float g_spawn_timer = 4.0f;
static bool g_village_raided_this_visit = false;
static bool g_island_provoked = false;

static unsigned int g_btn_held = 0;
static unsigned int g_btn_pressed = 0;
static float g_axis_x = 0.0f;
static float g_axis_y = 0.0f;

static const char *NAME_PRESETS[4] = { "CAPT. VANE", "ANNE BONNY", "RED RACKHAM", "DRAKE IRON" };
static const char *TRAIT_NAMES[3]  = { "NAVIGATOR (+SPD)", "DUELIST (+DMG)", "SMUGGLER (+GOLD)" };
static const uint32_t SKIN_COLS[4] = {
    COL_RGB(235, 195, 155), COL_RGB(205, 155, 110), COL_RGB(150, 100, 65), COL_RGB(95, 62, 42)
};
static const uint32_t COAT_COLS[4] = {
    COL_RGB(168, 36, 40), COL_RGB(32, 72, 152), COL_RGB(34, 134, 74), COL_RGB(84, 54, 104)
};
static const uint32_t HAT_COLS[4] = {
    COL_RGB(35, 30, 32), COL_RGB(115, 65, 28), COL_RGB(195, 155, 52), COL_RGB(148, 28, 38)
};

static const char *NPC_DIALOGS[6] = {
    "OUVI DIZER QUE HA TESOURO ENTERRADO EM EMERALD ATOLL!",
    "A MARINHA REFORCOU AS PATRULHAS EM SOVEREIGN STRAIT.",
    "CONSTRUA UMA BASE NUMA ILHA PEQUENA PARA GUARDAR SAQUE!",
    "SE MORRER, PERDE TODO O OURO CARREGADO. ENTERRE O SAQUE!",
    "FALE COM O MERCADOR DE DOURADO PARA COMPRAR UPGRADES.",
    "NAO NOS ATAQUE E DEIXAREMOS VOCE EXPLORAR EM PAZ..."
};

static void show_toast(const char *msg) {
    strncpy(g_toast, msg, sizeof(g_toast) - 1);
    g_toast[sizeof(g_toast) - 1] = '\0';
    g_toast_timer = 2.8f;
}

static void show_dialog(const char *speaker, const char *text) {
    strncpy(g_dialog_speaker, speaker, sizeof(g_dialog_speaker) - 1);
    g_dialog_speaker[sizeof(g_dialog_speaker) - 1] = '\0';
    strncpy(g_dialog_text, text, sizeof(g_dialog_text) - 1);
    g_dialog_text[sizeof(g_dialog_text) - 1] = '\0';
    g_dialog_timer = 4.2f;
    audio_play_sfx(SFX_TALK);
}

static void read_psp_input(void) {
    SceCtrlData pad;
    sceCtrlReadBufferPositive(&pad, 1);
    unsigned int prev = g_btn_held;
    g_btn_held = pad.Buttons;
    g_btn_pressed = g_btn_held & (~prev);

    int ax = (int)pad.Lx - 128;
    int ay = (int)pad.Ly - 128;
    g_axis_x = (abs(ax) > 22) ? ((float)ax / 128.0f) : 0.0f;
    g_axis_y = (abs(ay) > 22) ? ((float)ay / 128.0f) : 0.0f;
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
                audio_play_sfx(SFX_COIN);
                show_toast("MISSAO CONCLUIDA! +OURO E XP!");
                world_save_game();
            }
        }
    }
}

static void check_story_progress(int island_id, bool killed_boss) {
    if (g_player.story_chapter == 0 && island_id == 1) {
        g_player.story_chapter = 1; g_player.compass_shards = 1;
        g_player.gold += 200; world_add_xp(120);
        audio_play_sfx(SFX_COIN); show_toast("FRAGMENTO 1 OBTIDO! VA PARA SOVEREIGN CROWN");
        world_save_game();
    } else if (g_player.story_chapter == 1 && island_id == 2) {
        g_player.story_chapter = 2; g_player.compass_shards = 2;
        g_player.gold += 300; world_add_xp(160);
        audio_play_sfx(SFX_COIN); show_toast("FRAGMENTO 2 OBTIDO! VA PARA SMUGGLER'S HOOK");
        world_save_game();
    } else if (g_player.story_chapter == 2 && island_id == 4) {
        g_player.story_chapter = 3; g_player.compass_shards = 3;
        g_player.gold += 400; world_add_xp(220);
        audio_play_sfx(SFX_COIN); show_toast("FRAGMENTO 3 OBTIDO! VA PARA CINDER PENINSULA");
        world_save_game();
    } else if (g_player.story_chapter == 3 && island_id == 6) {
        g_player.story_chapter = 4; g_player.compass_shards = 4;
        g_player.gold += 500; world_add_xp(300);
        audio_play_sfx(SFX_COIN); show_toast("TODOS FRAGMENTOS! AFUNDE O DREAD SOVEREIGN!");
        world_save_game();
    } else if (g_player.story_chapter == 4 && killed_boss) {
        g_player.story_chapter = 5;
        g_player.gold += 1500; world_add_xp(600);
        audio_play_sfx(SFX_COIN); show_toast("VITORIA! VOCE DOMINA THE SHATTERED REACHES!");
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
        e->level = MAX_ENEMY_LEVEL;
        e->max_hp = 360 + e->level * 25;
        e->hp = e->max_hp;
        e->speed = 48.0f;
        e->bounty_value = 350;
        e->booty_drop = 750;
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

    e->level = world_calc_enemy_level((int)reg + 1);
    e->max_hp = 60 + e->level * 24;
    e->hp = e->max_hp;
    e->speed = 32.0f + (float)e->level * 1.4f;
    e->angle = ang + 3.14f;
    e->bounty_value = 40 + e->level * 12;
    e->booty_drop = 75 + e->level * 22;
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
            g_projs[i].life = is_land ? 0.85f : 1.5f;
            break;
        }
    }
}

static void enter_island_on_foot(int isl_id) {
    g_player.docked_island = isl_id;
    g_player.foot_x = 0.0f;
    g_player.foot_y = 85.0f;
    g_player.foot_angle = -1.57f;
    g_island_provoked = false;
    g_dialog_timer = 0.0f;
    memset(g_foes, 0, sizeof(g_foes));
    memset(g_projs, 0, sizeof(g_projs));

    Island *isl = &g_islands[isl_id];
    int slot = 0;

    /* Dedicated Shopkeeper / Merchant NPC on Major Islands (always present & friendly!) */
    if (isl->is_major) {
        g_foes[slot].active = true;
        g_foes[slot].x = -24.0f;
        g_foes[slot].y = 12.0f;
        g_foes[slot].angle = 1.57f;
        g_foes[slot].level = 1;
        g_foes[slot].max_hp = 999;
        g_foes[slot].hp = 999;
        g_foes[slot].is_merchant = true;
        slot++;
    }

    if (isl->on_cooldown) {
        g_village_raided_this_visit = true;
        show_toast("ILHA SAQUEADA! ATAQUE OUTRA ILHA PARA RESETAR");
    } else {
        g_village_raided_this_visit = false;
        int foe_count = isl->is_major ? (3 + isl->danger) : (2 + isl->danger / 2);
        if (foe_count > MAX_LAND_FOES - slot) foe_count = MAX_LAND_FOES - slot;
        int enemy_lv = world_calc_enemy_level(isl->danger);
        int ranged_count = 0; /* HARD CAP: Max 2 Buccaneers per island! */

        for (int i = 0; i < foe_count; i++) {
            int idx = slot + i;
            g_foes[idx].active = true;
            g_foes[idx].x = (float)((i % 3) * 40 - 40);
            g_foes[idx].y = -48.0f + (float)((i / 3) * 36);
            g_foes[idx].angle = 1.57f;
            g_foes[idx].level = enemy_lv;
            g_foes[idx].max_hp = 45 + enemy_lv * 18;
            g_foes[idx].hp = g_foes[idx].max_hp;
            g_foes[idx].is_guard = isl->is_major;
            g_foes[idx].dialog_id = (isl->id + i) % 6;

            bool want_ranged = isl->is_major ? ((i % 2) == 1) : ((isl->id % 2) == 1);
            if (want_ranged && ranged_count < 2) {
                g_foes[idx].is_ranged = true;
                ranged_count++;
            } else {
                g_foes[idx].is_ranged = false;
            }
        }
    }

    check_story_progress(isl_id, false);
    g_state = STATE_ON_FOOT;
}

static void handle_player_death(int avoid_island) {
    g_player.gold = 0;
    g_player.unsold_booty = 0;
    g_player.hp = g_player.max_hp;
    g_player.ship_hp = g_player.ship_max_hp;
    g_player.ship_speed = 0.0f;
    g_player.docked_island = -1;

    int resp = rand() % MAX_MAJOR_ISLANDS;
    if (resp == avoid_island) resp = (resp + 1) % MAX_MAJOR_ISLANDS;

    g_player.ship_x = g_islands[resp].x;
    g_player.ship_y = g_islands[resp].y + g_islands[resp].radius + 28.0f;
    g_player.ship_angle = -1.57f;
    g_state = STATE_SAILING;
    show_toast("VOCE MORREU! PERDEU OURO/SAQUE E RENASCEU LONGE!");
    world_save_game();
}

static void settle_or_use_base(int isl_id) {
    Island *b = &g_islands[isl_id];
    if (b->is_major) {
        show_toast("SO PODE CONSTRUIR BASE NAS 20 ILHAS PEQUENAS");
        return;
    }
    if (!b->base_settled) {
        if (g_player.gold >= 300) {
            g_player.gold -= 300;
            b->base_settled = true;
            g_player.home_base_island = isl_id;
            audio_play_sfx(SFX_COIN);
            show_toast("BASE PIRATA CONSTRUIDA! REPARO E COFRE!");
            world_save_game();
        } else {
            show_toast("PRECISA DE 300G PARA CONSTRUIR BASE");
        }
    } else {
        g_player.ship_hp = g_player.ship_max_hp;
        g_player.hp = g_player.max_hp;
        if (g_player.unsold_booty > 0) {
            b->base_stash_booty += g_player.unsold_booty;
            g_player.unsold_booty = 0;
            show_toast("NAVIO REPARADO E SAQUE GUARDADO NA BASE!");
        } else if (b->base_stash_booty > 0) {
            g_player.unsold_booty += b->base_stash_booty;
            b->base_stash_booty = 0;
            show_toast("SAQUE RETIRADO DO COFRE DA BASE!");
        } else {
            show_toast("BASE VISITADA: VIDA E CASCO RESTAURADOS!");
        }
        audio_play_sfx(SFX_COIN);
        world_save_game();
    }
}

static void update_sailing(float dt) {
    RegionId reg = world_get_region(g_player.ship_x, g_player.ship_y);
    audio_set_region(reg);

    float steer = g_axis_x;
    if (g_btn_held & PSP_CTRL_LEFT)  steer = -1.0f;
    if (g_btn_held & PSP_CTRL_RIGHT) steer = 1.0f;

    float throttle = -g_axis_y;
    if (g_btn_held & PSP_CTRL_UP)   throttle = 1.0f;
    if (g_btn_held & PSP_CTRL_DOWN) throttle = -0.5f;

    float max_spd = 75.0f + g_player.upg_sails * 12.0f + g_player.skill_seafaring * 8.0f
                    + (g_player.trait_idx == 0 ? 15.0f : 0.0f) - g_player.ship_class * 4.0f;
    g_player.ship_angle += steer * 2.0f * dt;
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
        if (dist < g_islands[i].radius + 28.0f) {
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
        if (g_btn_pressed & PSP_CTRL_CROSS) {
            enter_island_on_foot(near_isl);
            return;
        }
        if (g_btn_pressed & PSP_CTRL_TRIANGLE) {
            if (g_islands[near_isl].is_major) {
                g_player.docked_island = near_isl;
                g_shop_return_state = STATE_SAILING;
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
    if (((g_btn_pressed & PSP_CTRL_RTRIGGER) || (g_btn_pressed & PSP_CTRL_LTRIGGER)) && g_cannon_cd <= 0.0f) {
        int dmg = 20 + g_player.upg_cannons * 8 + g_player.ship_class * 10 + g_player.level * 2;
        float aim = (g_btn_pressed & PSP_CTRL_RTRIGGER) ? g_player.ship_angle : (g_player.ship_angle + 1.57f);
        fire_projectile(g_player.ship_x, g_player.ship_y, aim, 220.0f, true, false, dmg);
        if (g_player.ship_class >= 1) {
            fire_projectile(g_player.ship_x, g_player.ship_y, aim + 0.12f, 220.0f, true, false, dmg);
        }
        g_cannon_cd = 0.65f - g_player.skill_seafaring * 0.06f;
        if (g_cannon_cd < 0.25f) g_cannon_cd = 0.25f;
        audio_play_sfx(SFX_CANNON);
    }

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
                show_toast("O DREAD SOVEREIGN APARECEU!");
            }
        }
        if (active_cnt < 3 && (rand() % 100) < 6) {
            spawn_enemy_ship(false);
            show_toast("VELA A VISTA! NAVIO NO HORIZONTE!");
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
                int edmg = 8 + e->level * 2 + (e->is_boss ? 10 : 0);
                fire_projectile(e->x, e->y, target_ang, 155.0f, false, false, edmg);
                e->fire_cooldown = e->is_boss ? 1.4f : 2.2f;
                audio_play_sfx(SFX_CANNON);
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
                    audio_play_sfx(SFX_HIT);
                    if (e->hp <= 0) {
                        e->active = false;
                        g_player.unsold_booty += e->booty_drop;
                        world_add_xp(50 + e->level * 8);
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
                        else show_toast("NAVIO AFUNDADO! SAQUE COLETADO!");
                    }
                    break;
                }
            }
        } else {
            float dx = p->x - g_player.ship_x, dy = p->y - g_player.ship_y;
            if (dx * dx + dy * dy < 18.0f * 18.0f) {
                g_player.ship_hp -= p->damage;
                p->active = false;
                audio_play_sfx(SFX_HIT);
                if (g_player.ship_hp <= 0) {
                    handle_player_death(-1);
                }
            }
        }
    }

    if (g_btn_pressed & PSP_CTRL_SELECT) g_state = STATE_WORLD_MAP;
    if (g_btn_pressed & PSP_CTRL_START)  { g_menu_idx = 0; g_state = STATE_QUEST_LOG; }
}

static void use_shovel_action(void) {
    bool acted = false;
    for (int i = 0; i < MAX_BURIED_BOOTY; i++) {
        if (!g_buried[i].active || g_buried[i].island_id != g_player.docked_island) continue;
        float dx = g_buried[i].x - g_player.foot_x, dy = g_buried[i].y - g_player.foot_y;
        if (dx * dx + dy * dy < 28.0f * 28.0f) {
            g_player.unsold_booty += g_buried[i].value;
            g_buried[i].active = false;
            audio_play_sfx(SFX_COIN);
            show_toast("TESOURO DESENTERRADO!");
            update_quest_progress(1, g_player.docked_island);
            world_save_game();
            acted = true;
            break;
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
                audio_play_sfx(SFX_DIG);
                show_toast("SAQUE ENTERRADO COM SEGURANCA!");
                world_save_game();
                break;
            }
        }
    } else if (!acted) {
        show_toast("NADA PARA CAVAR OU ENTERRAR AQUI");
    }
}

static void update_on_foot(float dt) {
    Island *isl = &g_islands[g_player.docked_island];
    audio_set_region(isl->region);

    float turn = g_axis_x;
    if (g_btn_held & PSP_CTRL_LEFT)  turn = -1.0f;
    if (g_btn_held & PSP_CTRL_RIGHT) turn = 1.0f;

    float fwd = -g_axis_y;
    if (g_btn_held & PSP_CTRL_UP)   fwd = 1.0f;
    if (g_btn_held & PSP_CTRL_DOWN) fwd = -0.7f;

    g_player.foot_angle += turn * 2.5f * dt;
    if (fabsf(fwd) > 0.08f) {
        g_player.foot_x += cosf(g_player.foot_angle) * fwd * 75.0f * dt;
        g_player.foot_y += sinf(g_player.foot_angle) * fwd * 75.0f * dt;
        g_walk_phase += dt * 11.0f;
    }

    if (g_player.foot_x < -105.0f) g_player.foot_x = -105.0f;
    if (g_player.foot_x >  105.0f) g_player.foot_x =  105.0f;
    if (g_player.foot_y < -105.0f) g_player.foot_y = -105.0f;
    if (g_player.foot_y >  105.0f) g_player.foot_y =  105.0f;

    if (g_sword_cd > 0) g_sword_cd -= dt;
    if (g_gun_cd > 0)   g_gun_cd -= dt;
    if (g_sword_anim > 0) g_sword_anim -= dt;

    /* Tool Selector (L / R Triggers) */
    if (g_btn_pressed & PSP_CTRL_LTRIGGER) {
        g_player.active_tool = (g_player.active_tool + TOOL_COUNT - 1) % TOOL_COUNT;
    }
    if (g_btn_pressed & PSP_CTRL_RTRIGGER) {
        g_player.active_tool = (g_player.active_tool + 1) % TOOL_COUNT;
    }

    /* Use Active Tool (CROSS [X]) */
    if (g_btn_pressed & PSP_CTRL_CROSS) {
        if (g_player.active_tool == TOOL_SWORD && g_sword_cd <= 0.0f) {
            g_sword_cd = 0.35f;
            g_sword_anim = 0.25f;
            audio_play_sfx(SFX_SWORD);
            int dmg = 20 + g_player.sword_tier * 12 + g_player.upg_weapons * 6
                      + g_player.skill_swashbuckler * 6 + g_player.level * 2
                      + (g_player.trait_idx == 1 ? 8 : 0);
            for (int i = 0; i < MAX_LAND_FOES; i++) {
                if (!g_foes[i].active || g_foes[i].is_merchant) continue;
                float dx = g_foes[i].x - g_player.foot_x, dy = g_foes[i].y - g_player.foot_y;
                if (dx * dx + dy * dy < 32.0f * 32.0f) {
                    g_island_provoked = true;
                    world_mark_island_attacked(g_player.docked_island);
                    g_foes[i].hp -= dmg;
                    audio_play_sfx(SFX_HIT);
                    if (g_foes[i].hp <= 0) {
                        g_foes[i].active = false;
                        g_player.gold += 30 + g_foes[i].level * 4;
                        g_player.unsold_booty += 40 + g_foes[i].level * 6;
                        world_add_xp(28 + g_foes[i].level * 4);
                        audio_play_sfx(SFX_COIN);
                        show_toast("NPC DERROTADO! +OURO E SAQUE!");
                        world_save_game();
                    }
                }
            }
        } else if (g_player.active_tool == TOOL_GUN && g_gun_cd <= 0.0f) {
            g_gun_cd = 0.70f;
            audio_play_sfx(SFX_GUN);
            int dmg = 26 + g_player.gun_tier * 14 + g_player.upg_weapons * 7 + g_player.level * 2;
            fire_projectile(g_player.foot_x, g_player.foot_y, g_player.foot_angle, 220.0f, true, true, dmg);
            if (g_player.gun_tier == 2) {
                fire_projectile(g_player.foot_x, g_player.foot_y, g_player.foot_angle - 0.18f, 200.0f, true, true, dmg / 2);
                fire_projectile(g_player.foot_x, g_player.foot_y, g_player.foot_angle + 0.18f, 200.0f, true, true, dmg / 2);
            }
        } else if (g_player.active_tool == TOOL_SHOVEL) {
            use_shovel_action();
        } else if (g_player.active_tool == TOOL_HAMMER) {
            settle_or_use_base(g_player.docked_island);
        }
    }

    /* Interact with NPCs, Merchant Shop, or Village Loot Chest (CIRCLE [O]) */
    if (g_btn_pressed & PSP_CTRL_CIRCLE) {
        bool interacted = false;
        /* 1. Check nearby NPCs / Shopkeeper */
        for (int i = 0; i < MAX_LAND_FOES; i++) {
            if (!g_foes[i].active) continue;
            float dx = g_foes[i].x - g_player.foot_x, dy = g_foes[i].y - g_player.foot_y;
            if (dx * dx + dy * dy < 32.0f * 32.0f) {
                if (g_foes[i].is_merchant) {
                    /* Open Port Shop Menu directly while on the island! */
                    g_shop_return_state = STATE_ON_FOOT;
                    g_port_tab = 0;
                    g_menu_idx = 0;
                    g_state = STATE_PORT_MENU;
                    return;
                } else if (!g_island_provoked) {
                    show_dialog(g_foes[i].is_guard ? "GUARDA DA VILA" : "MORADOR PIRATA",
                                NPC_DIALOGS[g_foes[i].dialog_id % 6]);
                    interacted = true;
                    break;
                }
            }
        }
        /* 2. Check Village Loot Chest */
        if (!interacted && isl->has_village && !g_village_raided_this_visit) {
            float dx = 45.0f - g_player.foot_x, dy = -55.0f - g_player.foot_y;
            if (dx * dx + dy * dy < 38.0f * 38.0f) {
                int loot = 140 + isl->danger * 55 + g_player.skill_infamy * 25;
                g_player.unsold_booty += loot;
                g_player.bounty += 85 + isl->danger * 20;
                g_player.is_corsair = false;
                g_village_raided_this_visit = true;
                g_island_provoked = true;
                world_mark_island_attacked(g_player.docked_island);
                world_add_xp(55);
                audio_play_sfx(SFX_COIN);
                show_toast("VILA SAQUEADA! GUARDAS HOSTIS!");
                update_quest_progress(2, g_player.docked_island);
                world_save_game();
                interacted = true;
            }
        }
        if (!interacted) show_toast("APROXIME-SE DE UM NPC OU BAU PARA INTERAGIR");
    }

    /* Update Land NPCs */
    for (int i = 0; i < MAX_LAND_FOES; i++) {
        LandFoe *f = &g_foes[i];
        if (!f->active || f->is_merchant) continue;
        if (f->swing_anim > 0.0f) f->swing_anim -= dt;
        if (f->attack_cd > 0.0f)  f->attack_cd -= dt;

        if (!g_island_provoked) {
            f->angle = sinf(g_time * 0.6f + (float)i) * 1.5f;
            continue;
        }

        float dx = g_player.foot_x - f->x, dy = g_player.foot_y - f->y;
        float dist = sqrtf(dx * dx + dy * dy);
        f->angle = atan2f(dy, dx);

        if (f->is_ranged) {
            if (dist > 68.0f) {
                f->x += (dx / dist) * 28.0f * dt;
                f->y += (dy / dist) * 28.0f * dt;
                f->walk_phase += dt * 8.0f;
            } else if (dist < 38.0f && dist > 0.1f) {
                f->x -= (dx / dist) * 22.0f * dt;
                f->y -= (dy / dist) * 22.0f * dt;
                f->walk_phase += dt * 7.0f;
            }
            if (dist < 115.0f && f->attack_cd <= 0.0f) {
                int dmg = 8 + f->level * 2 - g_player.outfit_tier * 2;
                if (dmg < 4) dmg = 4;
                fire_projectile(f->x, f->y, f->angle, 145.0f, false, true, dmg);
                f->attack_cd = 1.7f;
                audio_play_sfx(SFX_GUN);
            }
        } else {
            if (dist < 130.0f && dist > 15.0f) {
                f->x += (dx / dist) * 36.0f * dt;
                f->y += (dy / dist) * 36.0f * dt;
                f->walk_phase += dt * 10.0f;
            }
            if (dist <= 18.0f && f->attack_cd <= 0.0f) {
                int dmg = 9 + f->level * 2 - g_player.outfit_tier * 2;
                if (dmg < 4) dmg = 4;
                g_player.hp -= dmg;
                f->attack_cd = 1.15f;
                f->swing_anim = 0.22f;
                audio_play_sfx(SFX_HIT);
                if (g_player.hp <= 0) {
                    handle_player_death(g_player.docked_island);
                    return;
                }
            }
        }
    }

    /* Update Land Bullets */
    for (int i = 0; i < MAX_PROJECTILES; i++) {
        Projectile *p = &g_projs[i];
        if (!p->active || !p->is_land) continue;
        p->x += p->vx * dt; p->y += p->vy * dt; p->life -= dt;
        if (p->life <= 0) { p->active = false; continue; }

        if (p->from_player) {
            for (int k = 0; k < MAX_LAND_FOES; k++) {
                if (!g_foes[k].active || g_foes[k].is_merchant) continue;
                float dx = p->x - g_foes[k].x, dy = p->y - g_foes[k].y;
                if (dx * dx + dy * dy < 14.0f * 14.0f) {
                    g_island_provoked = true;
                    world_mark_island_attacked(g_player.docked_island);
                    g_foes[k].hp -= p->damage;
                    p->active = false;
                    audio_play_sfx(SFX_HIT);
                    if (g_foes[k].hp <= 0) {
                        g_foes[k].active = false;
                        g_player.gold += 30 + g_foes[k].level * 4;
                        g_player.unsold_booty += 40 + g_foes[k].level * 6;
                        world_add_xp(28 + g_foes[k].level * 4);
                        audio_play_sfx(SFX_COIN);
                        show_toast("NPC DERROTADO! +OURO E SAQUE!");
                        world_save_game();
                    }
                    break;
                }
            }
        } else {
            float dx = p->x - g_player.foot_x, dy = p->y - g_player.foot_y;
            if (dx * dx + dy * dy < 12.0f * 12.0f) {
                g_player.hp -= p->damage;
                p->active = false;
                audio_play_sfx(SFX_HIT);
                if (g_player.hp <= 0) {
                    handle_player_death(g_player.docked_island);
                    return;
                }
            }
        }
    }

    if (g_btn_pressed & PSP_CTRL_TRIANGLE) {
        g_player.docked_island = -1;
        g_state = STATE_SAILING;
        world_save_game();
    }
    if (g_btn_pressed & PSP_CTRL_START) {
        g_prev_state = STATE_ON_FOOT;
        g_state = STATE_TUTORIAL;
    }
}

static void update_port_menu(void) {
    Island *isl = &g_islands[g_player.docked_island];
    int max_tabs = isl->has_corsair_hub ? 6 : 5;
    if (g_btn_pressed & PSP_CTRL_LTRIGGER) { g_port_tab = (g_port_tab + max_tabs - 1) % max_tabs; g_menu_idx = 0; }
    if (g_btn_pressed & PSP_CTRL_RTRIGGER) { g_port_tab = (g_port_tab + 1) % max_tabs; g_menu_idx = 0; }
    if (g_btn_pressed & PSP_CTRL_UP)   g_menu_idx = (g_menu_idx + 2) % 3;
    if (g_btn_pressed & PSP_CTRL_DOWN) g_menu_idx = (g_menu_idx + 1) % 3;

    if (g_btn_pressed & PSP_CTRL_CIRCLE) {
        if (g_shop_return_state == STATE_SAILING) g_player.docked_island = -1;
        g_state = g_shop_return_state;
        world_save_game();
        return;
    }

    if (g_btn_pressed & PSP_CTRL_CROSS) {
        if (g_port_tab == 0) {
            if (g_menu_idx == 0) {
                if (g_player.unsold_booty > 0) {
                    int bonus = g_player.unsold_booty * (g_player.skill_infamy * 10 + (g_player.trait_idx == 2 ? 15 : 0)) / 100;
                    g_player.gold += g_player.unsold_booty + bonus;
                    world_add_xp(g_player.unsold_booty / 4);
                    g_player.unsold_booty = 0;
                    audio_play_sfx(SFX_COIN); show_toast("TODO O SAQUE VENDIDO!");
                    world_save_game();
                } else show_toast("SEM SAQUE PARA VENDER");
            } else if (g_menu_idx == 1) {
                if (g_player.gold >= 50) {
                    g_player.gold -= 50;
                    g_player.ship_hp = g_player.ship_max_hp;
                    g_player.hp = g_player.max_hp;
                    audio_play_sfx(SFX_COIN); show_toast("NAVIO E VIDA RESTAURADOS!");
                } else show_toast("PRECISA DE 50G");
            } else {
                update_quest_progress(3, g_player.docked_island);
                world_refresh_quests();
                show_toast("MISSOES ATUALIZADAS!");
            }
        } else if (g_port_tab == 1) {
            int costs[3] = { 0, 450, 950 };
            if (g_menu_idx > g_player.ship_class && g_player.gold >= costs[g_menu_idx]) {
                g_player.gold -= costs[g_menu_idx];
                g_player.ship_class = g_menu_idx;
                g_player.ship_max_hp = 120 + g_player.ship_class * 60 + g_player.upg_hull * 20;
                g_player.ship_hp = g_player.ship_max_hp;
                audio_play_sfx(SFX_COIN); show_toast("NOVO NAVIO COMPRADO!");
                world_save_game();
            } else show_toast("JA POSSUI OU SEM OURO");
        } else if (g_port_tab == 2) {
            int cost = 200 + g_menu_idx * 250;
            if (g_menu_idx == 0 && g_player.sword_tier < 2 && g_player.gold >= 220) {
                g_player.gold -= 220; g_player.sword_tier++; audio_play_sfx(SFX_COIN); show_toast("NOVA ESPADA EQUIPADA!");
            } else if (g_menu_idx == 1 && g_player.gun_tier < 2 && g_player.gold >= 260) {
                g_player.gold -= 260; g_player.gun_tier++; audio_play_sfx(SFX_COIN); show_toast("NOVA PISTOLA EQUIPADA!");
            } else if (g_menu_idx == 2 && g_player.gold >= cost) {
                g_player.gold -= cost; g_player.upg_weapons++; audio_play_sfx(SFX_COIN); show_toast("ARMAS AFIADAS!");
            } else show_toast("NO MAXIMO OU SEM OURO");
            world_save_game();
        } else if (g_port_tab == 3) {
            int costs[3] = { 0, 180, 420 };
            if (g_menu_idx > g_player.outfit_tier && g_player.gold >= costs[g_menu_idx]) {
                g_player.gold -= costs[g_menu_idx];
                g_player.outfit_tier = g_menu_idx;
                g_player.max_hp += 20; g_player.hp = g_player.max_hp;
                audio_play_sfx(SFX_COIN); show_toast("NOVA ROUPA EQUIPADA!");
                world_save_game();
            } else show_toast("JA POSSUI OU SEM OURO");
        } else if (g_port_tab == 4) {
            if (g_menu_idx == 0 && g_player.upg_hull < 5 && g_player.gold >= 160) {
                g_player.gold -= 160; g_player.upg_hull++;
                g_player.ship_max_hp += 25; g_player.ship_hp = g_player.ship_max_hp;
                audio_play_sfx(SFX_COIN); show_toast("CASCO MELHORADO!");
            } else if (g_menu_idx == 1 && g_player.upg_sails < 5 && g_player.gold >= 160) {
                g_player.gold -= 160; g_player.upg_sails++; audio_play_sfx(SFX_COIN); show_toast("VELAS MELHORADAS!");
            } else if (g_menu_idx == 2 && g_player.upg_cannons < 5 && g_player.gold >= 180) {
                g_player.gold -= 180; g_player.upg_cannons++; audio_play_sfx(SFX_COIN); show_toast("CANHOES MELHORADOS!");
            } else show_toast("NO MAXIMO OU SEM OURO");
            world_save_game();
        } else if (g_port_tab == 5) {
            if (g_menu_idx == 0) {
                if (g_player.bounty > 0 && g_player.gold >= g_player.bounty) {
                    g_player.gold -= g_player.bounty; g_player.bounty = 0;
                    audio_play_sfx(SFX_COIN); show_toast("RECOMPENSA PAGA!"); world_save_game();
                } else show_toast("SEM RECOMPENSA OU SEM OURO");
            } else if (g_menu_idx == 1) {
                if (g_player.bounty == 0 && !g_player.is_corsair && g_player.gold >= 150) {
                    g_player.gold -= 150; g_player.is_corsair = true;
                    audio_play_sfx(SFX_COIN); show_toast("VOCE AGORA E UM CORSARIO!"); world_save_game();
                } else show_toast("PAGUE A RECOMPENSA E TENHA 150G");
            }
        }
    }
}

static void render_sailing_3d(void) {
    RegionId reg = world_get_region(g_player.ship_x, g_player.ship_y);
    uint32_t sky[4] = {
        COL_RGB(95, 190, 245), COL_RGB(78, 142, 218), COL_RGB(92, 170, 180), COL_RGB(102, 58, 74)
    };
    gfx_begin_frame(sky[reg]);

    float ex = g_player.ship_x - cosf(g_player.ship_angle) * 56.0f;
    float ez = g_player.ship_y - sinf(g_player.ship_angle) * 56.0f;
    float cx = g_player.ship_x + cosf(g_player.ship_angle) * 20.0f;
    float cz = g_player.ship_y + sinf(g_player.ship_angle) * 20.0f;
    gfx_set_camera(ex, 26.0f, ez, cx, 7.0f, cz);

    gfx_draw_ocean(g_player.ship_x, g_player.ship_y, reg, g_time);

    int near_isl = -1;
    for (int i = 0; i < MAX_ISLANDS; i++) {
        gfx_draw_island(&g_islands[i], g_player.ship_x, g_player.ship_y);
        float dx = g_player.ship_x - g_islands[i].x, dy = g_player.ship_y - g_islands[i].y;
        if (sqrtf(dx * dx + dy * dy) < g_islands[i].radius + 28.0f) near_isl = i;
    }

    for (int i = 0; i < MAX_ENEMIES; i++) {
        if (!g_enemies[i].active) continue;
        uint32_t hull = (g_enemies[i].faction == FACTION_MARINE) ? COL_RGB(48, 76, 152)
                      : ((g_enemies[i].faction == FACTION_CORSAIR) ? COL_RGB(178, 140, 44) : COL_RGB(115, 38, 38));
        uint32_t sail = g_enemies[i].is_boss ? COL_RGB(225, 44, 44) : COL_RGB(238, 232, 218);
        gfx_draw_ship(g_enemies[i].x, g_enemies[i].y, g_enemies[i].angle,
                      g_enemies[i].is_boss ? 1.5f : 1.0f, hull, sail,
                      g_enemies[i].is_boss ? 2 : 0, 1, 1, 2);
    }

    uint32_t p_sail = g_player.is_corsair ? COL_RGB(175, 218, 255) : COL_RGB(248, 240, 222);
    gfx_draw_ship(g_player.ship_x, g_player.ship_y, g_player.ship_angle, 1.0f,
                  COL_RGB(138, 86, 46), p_sail,
                  g_player.ship_class, g_player.upg_hull, g_player.upg_sails, g_player.upg_cannons);

    for (int i = 0; i < MAX_PROJECTILES; i++) {
        if (!g_projs[i].active || g_projs[i].is_land) continue;
        gfx_draw_cel_box(g_projs[i].x, 6.0f, g_projs[i].y, 3.0f, 3.0f, 3.0f, 0.0f, COL_RGB(28, 28, 32), -1, true);
    }

    /* 2000s Glossy PSP HUD */
    gfx_begin_2d();

    for (int i = 0; i < MAX_ENEMIES; i++) {
        if (!g_enemies[i].active) continue;
        float sx, sy;
        if (gfx_project_to_2d(g_enemies[i].x, 28.0f, g_enemies[i].y, &sx, &sy)) {
            char lv[12];
            snprintf(lv, sizeof(lv), "LV%d", g_enemies[i].level);
            gfx_text_shadow_2d((int)sx - 12, (int)sy - 15, lv, 1, COL_RGB(255, 220, 110));
            gfx_health_bar_2d((int)sx - 18, (int)sy - 6, 36, 5, g_enemies[i].hp, g_enemies[i].max_hp);
        }
    }

    gfx_glossy_panel_2d(6, 5, 398, 30, COL_RGBA(24, 52, 88, 225), COL_RGBA(10, 22, 42, 235), COL_RGB(228, 188, 84));
    gfx_text_shadow_2d(12, 10, "CASCO", 1, COL_RGB(245, 245, 250));
    gfx_health_bar_2d(50, 9, 76, 8, g_player.ship_hp, g_player.ship_max_hp);

    char hud[96], grid[4];
    world_grid_coord(g_player.ship_x, g_player.ship_y, grid);
    snprintf(hud, sizeof(hud), "G:%d SAQ:%d REC:%d LV:%d", g_player.gold, g_player.unsold_booty, g_player.bounty, g_player.level);
    gfx_text_shadow_2d(134, 10, hud, 1, COL_RGB(255, 235, 145));
    gfx_text_shadow_2d(12, 22, world_region_name(reg), 1, COL_RGB(145, 225, 250));
    gfx_text_shadow_2d(260, 22, g_player.is_corsair ? "CORSARIO" : "PIRATA", 1,
                       g_player.is_corsair ? COL_RGB(125, 220, 255) : COL_RGB(255, 128, 118));

    /* 2000s Compass Medallion (Top-Right) */
    gfx_glossy_panel_2d(410, 5, 64, 30, COL_RGBA(32, 46, 72, 230), COL_RGBA(14, 22, 38, 240), COL_RGB(228, 188, 84));
    gfx_text_shadow_2d(420, 10, "GRID", 1, COL_RGB(185, 210, 235));
    gfx_text_shadow_2d(426, 21, grid, 1, COL_RGB(255, 230, 115));

    if (near_isl >= 0) {
        gfx_glossy_panel_2d(16, SCREEN_H - 38, SCREEN_W - 32, 30, COL_RGBA(42, 32, 20, 235), COL_RGBA(22, 16, 10, 240), COL_RGB(238, 196, 88));
        char prompt[96];
        if (g_islands[near_isl].is_major) {
            snprintf(prompt, sizeof(prompt), "%s: [X] DESEMBARCAR   [^] LOJAS", g_islands[near_isl].name);
        } else {
            snprintf(prompt, sizeof(prompt), "%s: [X] DESEMBARCAR   [^] %s",
                     g_islands[near_isl].name,
                     g_islands[near_isl].base_settled ? "USAR BASE" : "CRIAR BASE (300G)");
        }
        gfx_text_shadow_2d(26, SCREEN_H - 27, prompt, 1, COL_RGB(255, 240, 145));
    } else {
        gfx_grad_rect_2d(0, SCREEN_H - 16, SCREEN_W, 16, COL_RGBA(18, 36, 62, 185), COL_RGBA(8, 16, 30, 225));
        gfx_text_shadow_2d(8, SCREEN_H - 12, "[R/L] CANHAO  [SEL] MAPA  [START] MISSOES & CONTROLES", 1, COL_RGB(225, 238, 250));
    }
}

static void render_on_foot_3d(void) {
    Island *isl = &g_islands[g_player.docked_island];
    uint32_t sky[4] = {
        COL_RGB(95, 190, 245), COL_RGB(78, 142, 218), COL_RGB(92, 170, 180), COL_RGB(102, 58, 74)
    };
    gfx_begin_frame(sky[isl->region]);

    float ex = g_player.foot_x - cosf(g_player.foot_angle) * 44.0f;
    float ez = g_player.foot_y - sinf(g_player.foot_angle) * 44.0f;
    float cx = g_player.foot_x + cosf(g_player.foot_angle) * 14.0f;
    float cz = g_player.foot_y + sinf(g_player.foot_angle) * 14.0f;
    gfx_set_camera(ex, 22.0f, ez, cx, 8.0f, cz);

    gfx_draw_ocean(0.0f, 0.0f, isl->region, g_time);

    uint32_t sand  = (isl->region == REGION_SE) ? COL_RGB(115, 104, 108) : COL_RGB(235, 212, 155);
    uint32_t grass = (isl->region == REGION_SE) ? COL_RGB(85, 72, 76)    : COL_RGB(108, 172, 78);
    gfx_draw_textured_ground(0.0f, 0.0f, 125.0f, 0.35f, TEX_SAND,  sand,  8.0f);
    gfx_draw_textured_ground(0.0f, 0.0f, 88.0f,  0.65f, TEX_GRASS, grass, 6.0f);

    /* Procedural 3D Grass Generation (swaying tufts!) */
    if (isl->region != REGION_SE) {
        uint32_t rng = isl->seed;
        for (int g = 0; g < 36; g++) {
            rng = rng * 1664525u + 1013904223u;
            float gx = (float)((int)((rng >> 16) % 150) - 75);
            rng = rng * 1664525u + 1013904223u;
            float gz = (float)((int)((rng >> 16) % 150) - 75);
            float sway = sinf(g_time * 2.2f + (float)g) * 0.6f;
            gfx_draw_grass_tuft(gx, 0.65f, gz, sway);
        }
    }

    /* Docked Boat at South Beach */
    gfx_draw_ship(0.0f, 138.0f, 0.0f, 0.9f, COL_RGB(138, 86, 46), COL_RGB(248, 240, 222),
                  g_player.ship_class, g_player.upg_hull, g_player.upg_sails, g_player.upg_cannons);

    gfx_draw_palm(-76.0f, 0.65f, -66.0f);
    gfx_draw_palm( 78.0f, 0.65f,  48.0f);
    gfx_draw_palm(-70.0f, 0.65f,  58.0f);

    /* Multi-House Village Cluster on Major Islands! */
    if (isl->has_village) {
        gfx_draw_house( 45.0f, 0.65f, -65.0f, 0.0f,  COL_RGB(228, 214, 188), COL_RGB(178, 54, 42));
        gfx_draw_house(-38.0f, 0.65f, -62.0f, 0.5f,  COL_RGB(218, 204, 182), COL_RGB(164, 68, 42));
        gfx_draw_house( 58.0f, 0.65f, -22.0f, 1.4f,  COL_RGB(224, 212, 192), COL_RGB(184, 58, 44));
        gfx_draw_house(-42.0f, 0.65f,  12.0f, -0.4f, COL_RGB(235, 220, 175), COL_RGB(48, 128, 175)); /* Market Shop House */
        if (!g_village_raided_this_visit) {
            gfx_draw_cel_box(45.0f, 3.0f, -50.0f, 7.0f, 5.0f, 5.0f, 0.0f, COL_RGB(245, 195, 48), TEX_WOOD, true);
        }
    }

    if (isl->base_settled) {
        gfx_draw_house(-40.0f, 0.65f, -40.0f, 0.3f, COL_RGB(132, 90, 54), COL_RGB(18, 190, 132));
    }

    for (int i = 0; i < MAX_BURIED_BOOTY; i++) {
        if (g_buried[i].active && g_buried[i].island_id == g_player.docked_island) {
            gfx_draw_cel_box(g_buried[i].x, 1.4f, g_buried[i].y, 8.0f, 2.0f, 8.0f, 0.78f, COL_RGB(135, 88, 48), TEX_SAND, true);
            gfx_draw_cel_box(g_buried[i].x, 2.8f, g_buried[i].y, 4.0f, 1.5f, 4.0f, 0.78f, COL_RGB(235, 45, 45), -1, true);
        }
    }

    /* Humanoid Cel-Shaded NPCs (Merchant, Swordsmen & max 2 Buccaneers) */
    for (int i = 0; i < MAX_LAND_FOES; i++) {
        if (!g_foes[i].active) continue;
        uint32_t coat = g_foes[i].is_ranged ? COL_RGB(148, 94, 34)
                      : (g_foes[i].is_guard ? COL_RGB(42, 72, 178) : COL_RGB(175, 44, 44));
        gfx_draw_humanoid(g_foes[i].x, 0.65f, g_foes[i].y, g_foes[i].angle, g_foes[i].walk_phase,
                          COL_RGB(225, 180, 140), coat, COL_RGB(35, 35, 40),
                          0, g_foes[i].is_ranged ? 1 : 0, 0, g_foes[i].swing_anim,
                          g_foes[i].is_ranged, g_foes[i].is_merchant, g_foes[i].is_ranged ? TOOL_GUN : TOOL_SWORD);
    }

    /* Humanoid Cel-Shaded Player Pirate holding the currently selected tool! */
    gfx_draw_humanoid(g_player.foot_x, 0.65f, g_player.foot_y, g_player.foot_angle, g_walk_phase,
                      SKIN_COLS[g_player.skin_idx], COAT_COLS[g_player.coat_idx], HAT_COLS[g_player.hat_idx],
                      g_player.sword_tier, g_player.gun_tier, g_player.outfit_tier, g_sword_anim,
                      false, false, g_player.active_tool);

    for (int i = 0; i < MAX_PROJECTILES; i++) {
        if (!g_projs[i].active || !g_projs[i].is_land) continue;
        gfx_draw_cel_box(g_projs[i].x, 6.5f, g_projs[i].y, 2.0f, 2.0f, 2.0f, 0.0f,
                         g_projs[i].from_player ? COL_RGB(255, 238, 110) : COL_RGB(255, 92, 68), -1, false);
    }

    /* 2000s Glossy HUD + Tool Selector Hotbar + RPG Dialogue Box */
    gfx_begin_2d();

    for (int i = 0; i < MAX_LAND_FOES; i++) {
        if (!g_foes[i].active) continue;
        float sx, sy;
        if (gfx_project_to_2d(g_foes[i].x, 19.0f, g_foes[i].y, &sx, &sy)) {
            if (g_foes[i].is_merchant) {
                gfx_text_shadow_2d((int)sx - 24, (int)sy - 10, "LOJA [O]", 1, COL_RGB(255, 235, 90));
            } else {
                char tag[18];
                snprintf(tag, sizeof(tag), "%s L%d", g_foes[i].is_ranged ? "BUC" : "SWD", g_foes[i].level);
                gfx_text_shadow_2d((int)sx - 18, (int)sy - 14, tag, 1,
                                   g_island_provoked ? COL_RGB(255, 110, 100) : COL_RGB(235, 240, 165));
                gfx_health_bar_2d((int)sx - 14, (int)sy - 4, 28, 4, g_foes[i].hp, g_foes[i].max_hp);
            }
        }
    }

    gfx_glossy_panel_2d(6, 5, SCREEN_W - 12, 24, COL_RGBA(24, 52, 88, 225), COL_RGBA(10, 22, 42, 235), COL_RGB(228, 188, 84));
    gfx_text_shadow_2d(12, 12, "HP", 1, COL_RGB(245, 245, 250));
    gfx_health_bar_2d(30, 11, 74, 8, g_player.hp, g_player.max_hp);

    char h[96];
    snprintf(h, sizeof(h), "%s | SAQ:%d | G:%d | %s",
             isl->name, g_player.unsold_booty, g_player.gold,
             g_island_provoked ? "HOSTIL" : "NEUTRO");
    gfx_text_shadow_2d(112, 12, h, 1, COL_RGB(255, 235, 150));

    /* 2000s Tool Selector Hotbar (Bottom-Right) */
    gfx_draw_tool_hotbar_2d(g_player.active_tool);

    /* Bottom Controls Strip */
    gfx_grad_rect_2d(0, SCREEN_H - 14, SCREEN_W, 14, COL_RGBA(16, 32, 56, 190), COL_RGBA(8, 16, 30, 230));
    gfx_text_shadow_2d(6, SCREEN_H - 11, "[X] USAR  [O] INTERAGIR/LOJA  [L/R] FERRAMENTA  [^] BARCO", 1, COL_RGB(235, 242, 252));

    /* RPG Dialogue Box when talking to NPCs */
    if (g_dialog_timer > 0.0f) {
        gfx_glossy_panel_2d(16, SCREEN_H - 82, SCREEN_W - 32, 42, COL_RGBA(22, 34, 58, 240), COL_RGBA(10, 18, 34, 245), COL_RGB(245, 208, 92));
        gfx_text_shadow_2d(26, SCREEN_H - 76, g_dialog_speaker, 1, COL_RGB(255, 224, 110));
        gfx_text_shadow_2d(26, SCREEN_H - 62, g_dialog_text, 1, COL_RGB(245, 248, 255));
    }
}

static void render_tutorial(void) {
    gfx_begin_frame(COL_RGB(12, 22, 36));
    gfx_begin_2d();
    gfx_glossy_panel_2d(14, 10, SCREEN_W - 28, SCREEN_H - 20, COL_RGBA(24, 48, 78, 240), COL_RGBA(12, 22, 40, 245), COL_RGB(232, 190, 86));
    gfx_text_shadow_2d(110, 18, "TUTORIAL DOS CONTROLES", 2, COL_RGB(252, 220, 115));

    gfx_text_shadow_2d(24, 46, "=== NO MAR (3D) ===", 1, COL_RGB(125, 220, 250));
    gfx_text_shadow_2d(24, 58, "ANALOG / D-PAD : NAVEGAR COM SEU NAVIO", 1, COL_RGB(240, 242, 248));
    gfx_text_shadow_2d(24, 69, "R / L TRIGGER  : DISPARAR CANHOES", 1, COL_RGB(240, 242, 248));
    gfx_text_shadow_2d(24, 80, "X / TRIANGULO  : DESEMBARCAR / LOJAS OU BASE", 1, COL_RGB(240, 242, 248));
    gfx_text_shadow_2d(24, 91, "SELECT / START : MAPA 28 ILHAS / MISSOES E SKILLS", 1, COL_RGB(240, 242, 248));

    gfx_text_shadow_2d(24, 112, "=== NAS ILHAS (SELETOR DE FERRAMENTAS) ===", 1, COL_RGB(125, 240, 160));
    gfx_text_shadow_2d(24, 124, "L / R TRIGGER  : TROCAR FERRAMENTA (ESPADA/PISTOLA/PA/BASE)", 1, COL_RGB(240, 242, 248));
    gfx_text_shadow_2d(24, 135, "CROSS [X]      : USAR FERRAMENTA SELECIONADA", 1, COL_RGB(240, 242, 248));
    gfx_text_shadow_2d(24, 146, "CIRCLE [O]     : INTERAGIR COM NPCS / ABRIR LOJA / SAQUEAR BAU", 1, COL_RGB(240, 242, 248));
    gfx_text_shadow_2d(24, 157, "TRIANGLE [^]   : VOLTAR AO BARCO (SALVA AUTOMATICAMENTE)", 1, COL_RGB(240, 242, 248));
    gfx_text_shadow_2d(24, 178, "DICA: NPCS SAO NEUTROS! FALE COM O MERCADOR DE DOURADO!", 1, COL_RGB(255, 232, 130));

    gfx_text_shadow_2d(104, 236, "APERTE [X] OU [O] PARA CONTINUAR", 1, COL_RGB(255, 230, 120));
}

static void render_world_map(void) {
    gfx_begin_frame(COL_RGB(12, 24, 38));
    gfx_begin_2d();

    int mx = 110, my = 12, mw = 248, mh = 248;
    gfx_glossy_panel_2d(mx - 4, my - 4, mw + 8, mh + 8, COL_RGB(38, 30, 20), COL_RGB(22, 18, 12), COL_RGB(228, 186, 84));
    gfx_rect_2d(mx, my, mw/2, mh/2, COL_RGB(31, 138, 150));
    gfx_rect_2d(mx+mw/2, my, mw/2, mh/2, COL_RGB(29, 93, 143));
    gfx_rect_2d(mx, my+mh/2, mw/2, mh/2, COL_RGB(28, 109, 107));
    gfx_rect_2d(mx+mw/2, my+mh/2, mw/2, mh/2, COL_RGB(54, 59, 82));

    for (int i = 0; i <= 8; i++) {
        gfx_line_2d(mx + i*(mw/8), my, mx + i*(mw/8), my + mh, COL_RGBA(255, 255, 255, 70));
        gfx_line_2d(mx, my + i*(mh/8), mx + mw, my + i*(mh/8), COL_RGBA(255, 255, 255, 70));
    }

    for (int i = 0; i < MAX_ISLANDS; i++) {
        int ix = mx + (int)(g_islands[i].x / WORLD_SIZE * mw);
        int iy = my + (int)(g_islands[i].y / WORLD_SIZE * mh);
        int sz = g_islands[i].is_major ? 7 : 4;
        uint32_t c = g_islands[i].base_settled ? COL_RGB(16, 185, 129)
                   : (g_islands[i].is_major ? COL_RGB(240, 200, 90) : COL_RGB(135, 190, 105));
        gfx_rect_2d(ix - sz/2, iy - sz/2, sz, sz, c);
    }

    for (int i = 0; i < MAX_BURIED_BOOTY; i++) {
        if (!g_buried[i].active) continue;
        Island *isl = &g_islands[g_buried[i].island_id];
        int bx = mx + (int)(isl->x / WORLD_SIZE * mw);
        int by = my + (int)(isl->y / WORLD_SIZE * mh);
        gfx_rect_2d(bx - 2, by - 2, 4, 4, COL_RGB(235, 55, 55));
    }

    int px = mx + (int)(g_player.ship_x / WORLD_SIZE * mw);
    int py = my + (int)(g_player.ship_y / WORLD_SIZE * mh);
    gfx_rect_2d(px - 3, py - 3, 6, 6, COL_RGB(255, 255, 255));

    gfx_text_shadow_2d(8, 16, "SHATTERED", 1, COL_RGB(246, 210, 120));
    gfx_text_shadow_2d(8, 28, "REACHES", 1, COL_RGB(246, 210, 120));
    gfx_text_shadow_2d(8, 52, "GOLD: MAJOR", 1, COL_RGB(240, 200, 90));
    gfx_text_shadow_2d(8, 66, "GRN:  BASE", 1, COL_RGB(16, 185, 129));
    gfx_text_shadow_2d(8, 80, "RED:  BOOTY", 1, COL_RGB(235, 55, 55));
    gfx_text_shadow_2d(8, 94, "WHT:  VOCE", 1, COL_RGB(255, 255, 255));
    gfx_text_shadow_2d(8, 244, "[SEL/O] VOLTAR", 1, COL_RGB(210, 220, 230));
}

static void render_port_menu(void) {
    Island *isl = &g_islands[g_player.docked_island];
    gfx_begin_frame(COL_RGB(16, 14, 12));
    gfx_begin_2d();

    gfx_glossy_panel_2d(10, 8, SCREEN_W - 20, SCREEN_H - 16, COL_RGB(48, 38, 26), COL_RGB(24, 18, 12), COL_RGB(232, 190, 86));

    static const char *tabs[6] = { "PORTO", "ESTALEIRO", "ARMAS", "ROUPAS", "UPGRADES", "CORSARIO" };
    char title[64];
    snprintf(title, sizeof(title), "%s - %s  (OURO: %d)", isl->name, tabs[g_port_tab], g_player.gold);
    gfx_text_shadow_2d(22, 18, title, 1, COL_RGB(255, 228, 128));
    gfx_text_shadow_2d(22, 34, "[L/R] TROCAR LOJA   [X] COMPRAR   [O] SAIR", 1, COL_RGB(200, 190, 170));

    const char *items[3] = { "", "", "" };
    if (g_port_tab == 0) {
        items[0] = "VENDER TODO O SAQUE";
        items[1] = "REPARAR NAVIO E VIDA (50G)";
        items[2] = "ATUALIZAR MISSOES";
    } else if (g_port_tab == 1) {
        items[0] = "SLOOP (INICIAL)";
        items[1] = "BRIGANTINE (450G - 2 CANHOES)";
        items[2] = "GALEAO (950G - CASCO PESADO)";
    } else if (g_port_tab == 2) {
        items[0] = "MELHORAR ESPADA TIER (220G)";
        items[1] = "MELHORAR PISTOLA TIER (260G)";
        items[2] = "AFIAR ARMAS +DANO (200G+)";
    } else if (g_port_tab == 3) {
        items[0] = "ROUPA INICIAL";
        items[1] = "CASACO BUCANEIRO (180G +20 HP)";
        items[2] = "TRAJE ALMIRANTE (420G +ARMADURA)";
    } else if (g_port_tab == 4) {
        items[0] = "BLINDAGEM DO CASCO (160G)";
        items[1] = "VELAS VELOCIDADE (160G)";
        items[2] = "CANHOES +DANO (180G)";
    } else {
        items[0] = "PAGAR RECOMPENSA ATUAL";
        items[1] = "VIRAR CORSARIO (150G)";
        items[2] = "(CORSARIOS SAO ALIADOS DA MARINHA)";
    }

    for (int i = 0; i < 3; i++) {
        bool sel = (i == g_menu_idx);
        gfx_glossy_panel_2d(24, 68 + i * 44, SCREEN_W - 48, 34,
                            sel ? COL_RGB(145, 100, 38) : COL_RGB(56, 44, 32),
                            sel ? COL_RGB(95, 62, 22)   : COL_RGB(36, 28, 20),
                            sel ? COL_RGB(255, 228, 108) : COL_RGB(115, 95, 65));
        gfx_text_shadow_2d(36, 80 + i * 44, items[i], 1, sel ? COL_RGB(255, 248, 175) : COL_RGB(225, 215, 195));
    }

    char stats[96];
    snprintf(stats, sizeof(stats), "SAQUE:%d  RECOMP:%d  CASCO:%d VELA:%d CANH:%d",
             g_player.unsold_booty, g_player.bounty, g_player.upg_hull, g_player.upg_sails, g_player.upg_cannons);
    gfx_text_shadow_2d(22, 228, stats, 1, COL_RGB(225, 212, 185));
}

static void render_quest_and_skills(void) {
    gfx_begin_frame(COL_RGB(12, 20, 32));
    gfx_begin_2d();
    gfx_glossy_panel_2d(10, 8, SCREEN_W - 20, SCREEN_H - 16, COL_RGB(26, 46, 74), COL_RGB(14, 24, 40), COL_RGB(228, 186, 84));

    gfx_text_shadow_2d(20, 16, "DIARIO DE BORDO, HISTORIA E SKILLS", 1, COL_RGB(252, 222, 122));
    gfx_text_shadow_2d(20, 30, world_story_objective(g_player.story_chapter), 1, COL_RGB(130, 238, 182));

    char sk[96];
    snprintf(sk, sizeof(sk), "LV:%d/50  XP:%d/%d  PONTOS:%d   [X] UPGRADE",
             g_player.level, g_player.xp, g_player.level * 100, g_player.skill_points);
    gfx_text_shadow_2d(20, 50, sk, 1, COL_RGB(255, 240, 160));

    const char *snames[3] = { "NAVEGACAO (VELOC/RECARGA)", "ESPADACHIM (DANO/VIDA)", "INFAMIA (+SAQUE)" };
    int svals[3] = { g_player.skill_seafaring, g_player.skill_swashbuckler, g_player.skill_infamy };
    for (int i = 0; i < 3; i++) {
        bool sel = (i == g_menu_idx);
        char line[64];
        snprintf(line, sizeof(line), "%s %s : LV %d/5", sel ? ">" : " ", snames[i], svals[i]);
        gfx_text_shadow_2d(22, 68 + i * 16, line, 1, sel ? COL_RGB(255, 235, 120) : COL_RGB(205, 218, 232));
    }

    gfx_text_shadow_2d(20, 126, "MISSOES SECUNDARIAS (AUTO-SALVAS):", 1, COL_RGB(246, 198, 102));
    for (int i = 0; i < 4; i++) {
        char ql[80];
        snprintf(ql, sizeof(ql), "- %s (%d/%d) REWARD:%dG",
                 g_quests[i].title, g_quests[i].progress, g_quests[i].target_count, g_quests[i].reward_gold);
        gfx_text_shadow_2d(22, 142 + i * 15, ql, 1,
                           g_quests[i].completed ? COL_RGB(100, 238, 152) : COL_RGB(222, 230, 238));
    }

    gfx_text_shadow_2d(20, 218, "[[]] SALVAR JOGO   [^] TUTORIAL CONTROLES", 1, COL_RGB(255, 232, 132));
    gfx_text_shadow_2d(20, 234, "[O / START] VOLTAR AO MAR", 1, COL_RGB(180, 224, 255));
}

int main(void) {
    setup_callbacks();
    sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);

    gfx_init();
    audio_init();
    world_init_islands();

    const float dt = 1.0f / 60.0f;

    while (g_running) {
        g_time += dt;
        read_psp_input();
        if (g_toast_timer > 0.0f) g_toast_timer -= dt;
        if (g_dialog_timer > 0.0f) g_dialog_timer -= dt;

        if (g_state == STATE_TITLE) {
            audio_set_region(REGION_NW);
            if (g_btn_pressed & PSP_CTRL_UP)   g_menu_idx = (g_menu_idx + 2) % 3;
            if (g_btn_pressed & PSP_CTRL_DOWN) g_menu_idx = (g_menu_idx + 1) % 3;
            if (g_btn_pressed & PSP_CTRL_CROSS) {
                if (g_menu_idx == 0 && world_has_save() && world_load_game()) {
                    g_state = STATE_SAILING;
                    show_toast("VIAGEM SALVA CARREGADA!");
                } else if (g_menu_idx == 1) {
                    world_new_game();
                    g_menu_idx = 0;
                    g_state = STATE_CHAR_CREATE;
                } else if (g_menu_idx == 2) {
                    g_prev_state = STATE_TITLE;
                    g_state = STATE_TUTORIAL;
                } else {
                    world_new_game();
                    g_menu_idx = 0;
                    g_state = STATE_CHAR_CREATE;
                }
            }

            gfx_begin_frame(COL_RGB(12, 24, 42));
            gfx_begin_2d();
            gfx_grad_rect_2d(0, 0, SCREEN_W, SCREEN_H, COL_RGB(22, 54, 96), COL_RGB(8, 16, 30));
            gfx_glossy_panel_2d(30, 24, SCREEN_W - 60, 70, COL_RGB(44, 34, 22), COL_RGB(22, 16, 10), COL_RGB(238, 196, 88));
            gfx_text_shadow_2d(46, 40, "THE SHATTERED REACHES 3D", 2, COL_RGB(255, 222, 118));
            gfx_text_shadow_2d(92, 70, "CEL-SHADED EDITION V4.0  -  OST REGIONAL", 1, COL_RGB(175, 225, 250));

            gfx_glossy_panel_2d(122, 110, 236, 88, COL_RGBA(24, 46, 76, 235), COL_RGBA(12, 22, 38, 245), COL_RGB(224, 184, 84));
            gfx_text_shadow_2d(146, 124, g_menu_idx == 0 ? "> CONTINUAR VIAGEM" : "  CONTINUAR VIAGEM", 1,
                               world_has_save() ? COL_RGB(255, 242, 165) : COL_RGB(120, 130, 140));
            gfx_text_shadow_2d(146, 146, g_menu_idx == 1 ? "> NOVO CAPITAO PIRATA" : "  NOVO CAPITAO PIRATA", 1, COL_RGB(255, 242, 165));
            gfx_text_shadow_2d(146, 168, g_menu_idx == 2 ? "> TUTORIAL CONTROLES" : "  TUTORIAL CONTROLES", 1, COL_RGB(140, 238, 192));
            gfx_text_shadow_2d(94, 228, "APERTE [X] PARA SELECIONAR  -  28 ILHAS", 1, COL_RGB(175, 205, 225));
        } else if (g_state == STATE_TUTORIAL) {
            if ((g_btn_pressed & PSP_CTRL_CROSS) || (g_btn_pressed & PSP_CTRL_CIRCLE) || (g_btn_pressed & PSP_CTRL_START)) {
                g_state = g_prev_state;
            }
            render_tutorial();
        } else if (g_state == STATE_CHAR_CREATE) {
            if (g_btn_pressed & PSP_CTRL_UP)   g_menu_idx = (g_menu_idx + 4) % 5;
            if (g_btn_pressed & PSP_CTRL_DOWN) g_menu_idx = (g_menu_idx + 1) % 5;
            if ((g_btn_pressed & PSP_CTRL_LEFT) || (g_btn_pressed & PSP_CTRL_RIGHT)) {
                int d = (g_btn_pressed & PSP_CTRL_RIGHT) ? 1 : -1;
                if (g_menu_idx == 0) {
                    static int ni = 0; ni = (ni + 4 + d) % 4;
                    strncpy(g_player.name, NAME_PRESETS[ni], sizeof(g_player.name) - 1);
                } else if (g_menu_idx == 1) g_player.skin_idx  = (g_player.skin_idx + 4 + d) % 4;
                else if (g_menu_idx == 2)   g_player.coat_idx  = (g_player.coat_idx + 4 + d) % 4;
                else if (g_menu_idx == 3)   g_player.hat_idx   = (g_player.hat_idx + 4 + d) % 4;
                else if (g_menu_idx == 4)   g_player.trait_idx = (g_player.trait_idx + 3 + d) % 3;
                audio_play_sfx(SFX_COIN);
            }
            if ((g_btn_pressed & PSP_CTRL_CROSS) || (g_btn_pressed & PSP_CTRL_START)) {
                world_save_game();
                g_prev_state = STATE_SAILING;
                g_state = STATE_TUTORIAL;
                show_toast("ZARPAR! BUSQUE O FRAGMENTO 1 EM EMERALD ATOLL!");
            }

            gfx_begin_frame(COL_RGB(22, 18, 14));
            gfx_begin_2d();
            gfx_glossy_panel_2d(16, 12, SCREEN_W - 32, SCREEN_H - 24, COL_RGB(46, 36, 24), COL_RGB(24, 18, 12), COL_RGB(232, 190, 86));
            gfx_text_shadow_2d(120, 24, "CRIE SEU CAPITAO PIRATA", 1, COL_RGB(252, 222, 122));
            char buf[64];
            snprintf(buf, sizeof(buf), "%s NOME:   %s", g_menu_idx==0?">":" ", g_player.name);
            gfx_text_shadow_2d(40, 68, buf, 1, COL_RGB(242, 232, 212));
            snprintf(buf, sizeof(buf), "%s PELE:   ESTILO %d", g_menu_idx==1?">":" ", g_player.skin_idx+1);
            gfx_text_shadow_2d(40, 92, buf, 1, COL_RGB(242, 232, 212));
            snprintf(buf, sizeof(buf), "%s CASACO: COR %d", g_menu_idx==2?">":" ", g_player.coat_idx+1);
            gfx_text_shadow_2d(40, 116, buf, 1, COL_RGB(242, 232, 212));
            snprintf(buf, sizeof(buf), "%s CHAPEU: ESTILO %d", g_menu_idx==3?">":" ", g_player.hat_idx+1);
            gfx_text_shadow_2d(40, 140, buf, 1, COL_RGB(242, 232, 212));
            snprintf(buf, sizeof(buf), "%s CLASSE: %s", g_menu_idx==4?">":" ", TRAIT_NAMES[g_player.trait_idx]);
            gfx_text_shadow_2d(40, 164, buf, 1, COL_RGB(242, 232, 212));

            gfx_glossy_panel_2d(320, 56, 76, 110, COL_RGB(28, 48, 76), COL_RGB(14, 24, 42), COL_RGB(228, 186, 84));
            gfx_rect_2d(340, 108, 36, 44, COAT_COLS[g_player.coat_idx]);
            gfx_rect_2d(346, 82,  24, 26, SKIN_COLS[g_player.skin_idx]);
            gfx_rect_2d(336, 68,  44, 16, HAT_COLS[g_player.hat_idx]);

            gfx_text_shadow_2d(40, 224, "[ESQ/DIR] ALTERAR   [X] ZARPAR!", 1, COL_RGB(140, 238, 185));
        } else if (g_state == STATE_SAILING) {
            update_sailing(dt);
            render_sailing_3d();
        } else if (g_state == STATE_ON_FOOT) {
            update_on_foot(dt);
            render_on_foot_3d();
        } else if (g_state == STATE_PORT_MENU) {
            update_port_menu();
            render_port_menu();
        } else if (g_state == STATE_WORLD_MAP) {
            if ((g_btn_pressed & PSP_CTRL_SELECT) || (g_btn_pressed & PSP_CTRL_CIRCLE)) g_state = STATE_SAILING;
            render_world_map();
        } else if (g_state == STATE_QUEST_LOG) {
            if (g_btn_pressed & PSP_CTRL_UP)   g_menu_idx = (g_menu_idx + 2) % 3;
            if (g_btn_pressed & PSP_CTRL_DOWN) g_menu_idx = (g_menu_idx + 1) % 3;
            if ((g_btn_pressed & PSP_CTRL_CROSS) && g_player.skill_points > 0) {
                if (g_menu_idx == 0 && g_player.skill_seafaring < 5) { g_player.skill_seafaring++; g_player.skill_points--; }
                else if (g_menu_idx == 1 && g_player.skill_swashbuckler < 5) { g_player.skill_swashbuckler++; g_player.skill_points--; g_player.max_hp += 15; }
                else if (g_menu_idx == 2 && g_player.skill_infamy < 5) { g_player.skill_infamy++; g_player.skill_points--; }
                audio_play_sfx(SFX_COIN);
                world_save_game();
            }
            if (g_btn_pressed & PSP_CTRL_SQUARE) {
                world_save_game();
                show_toast("JOGO SALVO NO MEMORY STICK!");
            }
            if (g_btn_pressed & PSP_CTRL_TRIANGLE) {
                g_prev_state = STATE_QUEST_LOG;
                g_state = STATE_TUTORIAL;
            }
            if ((g_btn_pressed & PSP_CTRL_CIRCLE) || (g_btn_pressed & PSP_CTRL_START)) g_state = STATE_SAILING;
            render_quest_and_skills();
        }

        if (g_toast_timer > 0.0f) {
            gfx_glossy_panel_2d(26, 38, SCREEN_W - 52, 20, COL_RGBA(178, 82, 20, 240), COL_RGBA(118, 48, 12, 245), COL_RGB(255, 228, 118));
            gfx_text_shadow_2d(36, 44, g_toast, 1, COL_RGB(255, 248, 220));
        }

        gfx_end_frame();
    }

    world_save_game();
    audio_shutdown();
    gfx_shutdown();
    sceKernelExitGame();
    return 0;
}
