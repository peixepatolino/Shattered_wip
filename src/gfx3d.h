#ifndef GFX3D_H
#define GFX3D_H

#include "types.h"

typedef struct {
    float x, y, z;
} Vec3f;

void gfx_init(void);
void gfx_shutdown(void);

void gfx_begin_frame(uint32_t sky_color);
void gfx_end_frame(void);

/* 3D Camera & Geometry */
void gfx_set_camera(float ex, float ey, float ez, float cx, float cy, float cz);
bool gfx_project_to_2d(float wx, float wy, float wz, float *sx, float *sy);

void gfx_draw_ocean(float center_x, float center_z, RegionId reg, float time_sec);
void gfx_draw_box(float cx, float cy, float cz, float sx, float sy, float sz, float yaw, uint32_t col);
void gfx_draw_ship(float wx, float wz, float yaw, float scale, uint32_t hull_col, uint32_t sail_col,
                   int ship_class, int upg_hull, int upg_sails, int upg_cannons);
void gfx_draw_island(const Island *isl, float cam_x, float cam_z);
void gfx_draw_pirate(float wx, float wy, float wz, float yaw, float walk_phase,
                     uint32_t skin, uint32_t coat, uint32_t hat,
                     int sword_tier, int gun_tier, int outfit_tier,
                     float swing_anim, bool is_ranged);
void gfx_draw_house(float wx, float wy, float wz, float yaw, uint32_t wall, uint32_t roof);
void gfx_draw_palm(float wx, float wy, float wz);
void gfx_draw_textured_ground(float cx, float cz, float half_size, float y, int tex_id, uint32_t tint, float uv_rep);

/* 2000s-Style Hardware 2D UI */
void gfx_begin_2d(void);
void gfx_rect_2d(int x, int y, int w, int h, uint32_t col);
void gfx_grad_rect_2d(int x, int y, int w, int h, uint32_t col_top, uint32_t col_bot);
void gfx_panel_2d(int x, int y, int w, int h, uint32_t top_col, uint32_t bot_col, uint32_t border_col);
void gfx_line_2d(int x1, int y1, int x2, int y2, uint32_t col);
void gfx_text_2d(int x, int y, const char *str, int scale, uint32_t col);
void gfx_text_shadow_2d(int x, int y, const char *str, int scale, uint32_t col);
void gfx_health_bar_2d(int x, int y, int w, int h, int hp, int max_hp);

#endif
