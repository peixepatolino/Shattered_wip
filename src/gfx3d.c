#include "gfx3d.h"
#include <pspgu.h>
#include <pspgum.h>
#include <pspdisplay.h>
#include <pspge.h>
#include <pspkernel.h>
#include <math.h>
#include <string.h>
#include <ctype.h>

#define BUF_WIDTH 512
#define SCR_WIDTH 480
#define SCR_HEIGHT 272
#define TEX_SZ 64

typedef struct {
    uint32_t color;
    float x, y, z;
} GuVert;

typedef struct {
    float u, v;
    uint32_t color;
    float x, y, z;
} GuTexVert;

static unsigned int __attribute__((aligned(16))) g_list[262144];
static void *g_fbp0 = (void *)0;
static void *g_fbp1 = (void *)(BUF_WIDTH * SCR_HEIGHT * 4);
static void *g_zbp  = (void *)(BUF_WIDTH * SCR_HEIGHT * 8);

/* Procedural 64x64 32-bit Textures (16-byte aligned for PSP GE) */
static uint32_t __attribute__((aligned(16))) g_tex_water[TEX_SZ * TEX_SZ];
static uint32_t __attribute__((aligned(16))) g_tex_sand[TEX_SZ * TEX_SZ];
static uint32_t __attribute__((aligned(16))) g_tex_grass[TEX_SZ * TEX_SZ];

static Vec3f g_cam_eye, g_cam_fwd, g_cam_right, g_cam_up;

static const uint8_t FONT5X7[64][5] = {
    {0x00,0x00,0x00,0x00,0x00},{0x00,0x00,0x5F,0x00,0x00},{0x00,0x07,0x00,0x07,0x00},{0x14,0x7F,0x14,0x7F,0x14},
    {0x24,0x2A,0x7F,0x2A,0x12},{0x23,0x13,0x08,0x64,0x62},{0x36,0x49,0x55,0x22,0x50},{0x00,0x05,0x03,0x00,0x00},
    {0x00,0x1C,0x22,0x41,0x00},{0x00,0x41,0x22,0x1C,0x00},{0x14,0x08,0x3E,0x08,0x14},{0x08,0x08,0x3E,0x08,0x08},
    {0x00,0x50,0x30,0x00,0x00},{0x08,0x08,0x08,0x08,0x08},{0x00,0x60,0x60,0x00,0x00},{0x20,0x10,0x08,0x04,0x02},
    {0x3E,0x51,0x49,0x45,0x3E},{0x00,0x42,0x7F,0x40,0x00},{0x42,0x61,0x51,0x49,0x46},{0x21,0x41,0x45,0x4B,0x31},
    {0x18,0x14,0x12,0x7F,0x10},{0x27,0x45,0x45,0x45,0x39},{0x3C,0x4A,0x49,0x49,0x30},{0x01,0x71,0x09,0x05,0x03},
    {0x36,0x49,0x49,0x49,0x36},{0x06,0x49,0x49,0x29,0x1E},{0x00,0x36,0x36,0x00,0x00},{0x00,0x56,0x36,0x00,0x00},
    {0x08,0x14,0x22,0x41,0x00},{0x14,0x14,0x14,0x14,0x14},{0x00,0x41,0x22,0x14,0x08},{0x02,0x01,0x51,0x09,0x06},
    {0x32,0x49,0x79,0x41,0x3E},{0x7E,0x11,0x11,0x11,0x7E},{0x7F,0x49,0x49,0x49,0x36},{0x3E,0x41,0x41,0x41,0x22},
    {0x7F,0x41,0x41,0x22,0x1C},{0x7F,0x49,0x49,0x49,0x41},{0x7F,0x09,0x09,0x09,0x01},{0x3E,0x41,0x49,0x49,0x7A},
    {0x7F,0x08,0x08,0x08,0x7F},{0x00,0x41,0x7F,0x41,0x00},{0x20,0x40,0x41,0x3F,0x01},{0x7F,0x08,0x14,0x22,0x41},
    {0x7F,0x40,0x40,0x40,0x40},{0x7F,0x02,0x0C,0x02,0x7F},{0x7F,0x04,0x08,0x10,0x7F},{0x3E,0x41,0x41,0x41,0x3E},
    {0x7F,0x09,0x09,0x09,0x06},{0x3E,0x41,0x51,0x21,0x5E},{0x7F,0x09,0x19,0x29,0x46},{0x46,0x49,0x49,0x49,0x31},
    {0x01,0x01,0x7F,0x01,0x01},{0x3F,0x40,0x40,0x40,0x3F},{0x1F,0x20,0x40,0x20,0x1F},{0x3F,0x40,0x38,0x40,0x3F},
    {0x63,0x14,0x08,0x14,0x63},{0x07,0x08,0x70,0x08,0x07},{0x61,0x51,0x49,0x45,0x43},{0x00,0x7F,0x41,0x41,0x00},
    {0x02,0x04,0x08,0x10,0x20},{0x00,0x41,0x41,0x7F,0x00},{0x04,0x02,0x01,0x02,0x04},{0x40,0x40,0x40,0x40,0x40}
};

static uint32_t shade_col(uint32_t col, float f) {
    int r = (int)((col & 0xFF) * f);
    int g = (int)(((col >> 8) & 0xFF) * f);
    int b = (int)(((col >> 16) & 0xFF) * f);
    int a = (int)((col >> 24) & 0xFF);
    if (r > 255) r = 255;
    if (g > 255) g = 255;
    if (b > 255) b = 255;
    return COL_RGBA(r, g, b, a);
}

static void generate_textures(void) {
    uint32_t rng = 987654321u;
    for (int y = 0; y < TEX_SZ; y++) {
        for (int x = 0; x < TEX_SZ; x++) {
            /* Seamless Water Ripple Texture */
            float fx = (float)x / (float)TEX_SZ * 6.28318f;
            float fy = (float)y / (float)TEX_SZ * 6.28318f;
            float w = sinf(fx * 2.0f + sinf(fy * 2.0f)) * 0.5f + cosf(fy * 3.0f - fx) * 0.5f;
            int wv = 195 + (int)(w * 42.0f);
            if (wv > 255) wv = 255;
            if (wv < 130) wv = 130;
            g_tex_water[y * TEX_SZ + x] = COL_RGB(wv - 12, wv, wv);

            /* Seamless Sand Grain Texture */
            rng = rng * 1664525u + 1013904223u;
            int n = (int)((rng >> 24) & 31) - 16;
            int sv = 225 + n;
            if (sv > 255) sv = 255;
            g_tex_sand[y * TEX_SZ + x] = COL_RGB(sv, sv - 6, sv - 18);

            /* Seamless Grass/Foliage Texture */
            rng = rng * 1664525u + 1013904223u;
            int gn = (int)((rng >> 24) & 31) - 16;
            int gv = 215 + gn + (int)(sinf(fx * 4.0f) * 10.0f);
            if (gv > 255) gv = 255;
            if (gv < 140) gv = 140;
            g_tex_grass[y * TEX_SZ + x] = COL_RGB(gv - 20, gv, gv - 25);
        }
    }
    sceKernelDcacheWritebackAll();
}

void gfx_init(void) {
    generate_textures();
    sceGuInit();
    sceGuStart(GU_DIRECT, g_list);
    sceGuDrawBuffer(GU_PSM_8888, g_fbp0, BUF_WIDTH);
    sceGuDispBuffer(SCR_WIDTH, SCR_HEIGHT, g_fbp1, BUF_WIDTH);
    sceGuDepthBuffer(g_zbp, BUF_WIDTH);
    sceGuOffset(2048 - (SCR_WIDTH / 2), 2048 - (SCR_HEIGHT / 2));
    sceGuViewport(2048, 2048, SCR_WIDTH, SCR_HEIGHT);
    sceGuDepthRange(65535, 0);
    sceGuScissor(0, 0, SCR_WIDTH, SCR_HEIGHT);
    sceGuEnable(GU_SCISSOR_TEST);
    sceGuDepthFunc(GU_GEQUAL);
    sceGuEnable(GU_DEPTH_TEST);
    sceGuFrontFace(GU_CW);
    sceGuShadeModel(GU_SMOOTH);
    sceGuDisable(GU_CULL_FACE);
    sceGuDisable(GU_TEXTURE_2D);
    sceGuEnable(GU_CLIP_PLANES);
    sceGuFinish();
    sceGuSync(0, 0);
    sceDisplayWaitVblankStart();
    sceGuDisplay(GU_TRUE);
}

void gfx_shutdown(void) {
    sceGuTerm();
}

void gfx_begin_frame(uint32_t sky_color) {
    sceGuStart(GU_DIRECT, g_list);
    sceGuClearColor(sky_color);
    sceGuClearDepth(0);
    sceGuClear(GU_COLOR_BUFFER_BIT | GU_DEPTH_BUFFER_BIT);
    sceGuEnable(GU_DEPTH_TEST);
    sceGuDisable(GU_BLEND);
    sceGuDisable(GU_TEXTURE_2D);

    sceGumMatrixMode(GU_PROJECTION);
    sceGumLoadIdentity();
    sceGumPerspective(60.0f, (float)SCR_WIDTH / (float)SCR_HEIGHT, 1.5f, 900.0f);

    sceGumMatrixMode(GU_VIEW);
    sceGumLoadIdentity();

    sceGumMatrixMode(GU_MODEL);
    sceGumLoadIdentity();
}

void gfx_end_frame(void) {
    sceGuFinish();
    sceGuSync(0, 0);
    sceDisplayWaitVblankStart();
    sceGuSwapBuffers();
}

void gfx_set_camera(float ex, float ey, float ez, float cx, float cy, float cz) {
    ScePspFVector3 eye = {ex, ey, ez};
    ScePspFVector3 ctr = {cx, cy, cz};
    ScePspFVector3 up  = {0.0f, 1.0f, 0.0f};

    sceGumMatrixMode(GU_VIEW);
    sceGumLoadIdentity();
    sceGumLookAt(&eye, &ctr, &up);
    sceGumMatrixMode(GU_MODEL);
    sceGumLoadIdentity();

    g_cam_eye = (Vec3f){ex, ey, ez};
    float fx = cx - ex, fy = cy - ey, fz = cz - ez;
    float fl = sqrtf(fx*fx + fy*fy + fz*fz);
    if (fl < 0.001f) fl = 1.0f;
    g_cam_fwd = (Vec3f){fx/fl, fy/fl, fz/fl};
    float rx = -g_cam_fwd.z, ry = 0.0f, rz = g_cam_fwd.x;
    float rl = sqrtf(rx*rx + rz*rz);
    if (rl < 0.001f) rl = 1.0f;
    g_cam_right = (Vec3f){rx/rl, ry, rz/rl};
    g_cam_up = (Vec3f){
        g_cam_right.y * g_cam_fwd.z - g_cam_right.z * g_cam_fwd.y,
        g_cam_right.z * g_cam_fwd.x - g_cam_right.x * g_cam_fwd.z,
        g_cam_right.x * g_cam_fwd.y - g_cam_right.y * g_cam_fwd.x
    };
}

bool gfx_project_to_2d(float wx, float wy, float wz, float *sx, float *sy) {
    float dx = wx - g_cam_eye.x;
    float dy = wy - g_cam_eye.y;
    float dz = wz - g_cam_eye.z;
    float z = dx * g_cam_fwd.x + dy * g_cam_fwd.y + dz * g_cam_fwd.z;
    if (z < 2.0f || z > 500.0f) return false;
    float x = dx * g_cam_right.x + dy * g_cam_right.y + dz * g_cam_right.z;
    float y = dx * g_cam_up.x + dy * g_cam_up.y + dz * g_cam_up.z;
    float f = (SCR_HEIGHT * 0.5f) / tanf(30.0f * 3.14159f / 180.0f);
    *sx = SCR_WIDTH * 0.5f + (x * f) / z;
    *sy = SCR_HEIGHT * 0.5f - (y * f) / z;
    return true;
}

static void draw_tri_3d(Vec3f a, Vec3f b, Vec3f c, uint32_t col) {
    GuVert *v = (GuVert *)sceGuGetMemory(3 * sizeof(GuVert));
    v[0].color = col; v[0].x = a.x; v[0].y = a.y; v[0].z = a.z;
    v[1].color = col; v[1].x = b.x; v[1].y = b.y; v[1].z = b.z;
    v[2].color = col; v[2].x = c.x; v[2].y = c.y; v[2].z = c.z;
    sceGumDrawArray(GU_TRIANGLES, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 3, 0, v);
}

static void draw_quad_3d(Vec3f a, Vec3f b, Vec3f c, Vec3f d, uint32_t col) {
    GuVert *v = (GuVert *)sceGuGetMemory(6 * sizeof(GuVert));
    v[0].color = col; v[0].x = a.x; v[0].y = a.y; v[0].z = a.z;
    v[1].color = col; v[1].x = b.x; v[1].y = b.y; v[1].z = b.z;
    v[2].color = col; v[2].x = c.x; v[2].y = c.y; v[2].z = c.z;
    v[3].color = col; v[3].x = a.x; v[3].y = a.y; v[3].z = a.z;
    v[4].color = col; v[4].x = c.x; v[4].y = c.y; v[4].z = c.z;
    v[5].color = col; v[5].x = d.x; v[5].y = d.y; v[5].z = d.z;
    sceGumDrawArray(GU_TRIANGLES, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 6, 0, v);
}

static Vec3f rot_y(Vec3f p, float yaw) {
    float c = cosf(yaw), s = sinf(yaw);
    return (Vec3f){ p.x * c - p.z * s, p.y, p.x * s + p.z * c };
}

static Vec3f vadd(Vec3f a, Vec3f b) {
    return (Vec3f){ a.x + b.x, a.y + b.y, a.z + b.z };
}

static void bind_texture(int tex_id) {
    uint32_t *tex = (tex_id == 0) ? g_tex_water : ((tex_id == 1) ? g_tex_sand : g_tex_grass);
    sceGuEnable(GU_TEXTURE_2D);
    sceGuTexMode(GU_PSM_8888, 0, 0, 0);
    sceGuTexImage(0, TEX_SZ, TEX_SZ, TEX_SZ, tex);
    sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA);
    sceGuTexFilter(GU_LINEAR, GU_LINEAR);
    sceGuTexWrap(GU_REPEAT, GU_REPEAT);
}

void gfx_draw_textured_ground(float cx, float cz, float half_size, float y, int tex_id, uint32_t tint, float uv_rep) {
    bind_texture(tex_id);
    const int N = 4;
    float step = (half_size * 2.0f) / (float)N;
    float uv_step = uv_rep / (float)N;
    float x0 = cx - half_size;
    float z0 = cz - half_size;
    GuTexVert *v = (GuTexVert *)sceGuGetMemory(N * N * 6 * sizeof(GuTexVert));
    int idx = 0;
    for (int gz = 0; gz < N; gz++) {
        for (int gx = 0; gx < N; gx++) {
            float ax = x0 + gx * step, bx = ax + step;
            float az = z0 + gz * step, bz = az + step;
            float u1 = gx * uv_step, u2 = u1 + uv_step;
            float v1 = gz * uv_step, v2 = v1 + uv_step;
            v[idx++] = (GuTexVert){u1, v1, tint, ax, y, az};
            v[idx++] = (GuTexVert){u2, v1, tint, bx, y, az};
            v[idx++] = (GuTexVert){u2, v2, tint, bx, y, bz};
            v[idx++] = (GuTexVert){u1, v1, tint, ax, y, az};
            v[idx++] = (GuTexVert){u2, v2, tint, bx, y, bz};
            v[idx++] = (GuTexVert){u1, v2, tint, ax, y, bz};
        }
    }
    sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, idx, 0, v);
    sceGuDisable(GU_TEXTURE_2D);
}

void gfx_draw_ocean(float center_x, float center_z, RegionId reg, float time_sec) {
    uint32_t sea[4] = {
        COL_RGB(34, 158, 178), COL_RGB(32, 108, 172), COL_RGB(34, 128, 126), COL_RGB(62, 66, 98)
    };
    bind_texture(0);
    /* Fine 12x12 ocean grid (70-unit tiles) prevents PSP GU guard-band corner clipping */
    const int N = 12;
    float step = 70.0f;
    float span = step * (float)N;
    float x0 = center_x - span * 0.5f;
    float z0 = center_z - span * 0.5f;
    float u_off = time_sec * 0.15f;
    float v_off = time_sec * 0.10f;
    float uv_scale = 0.035f;

    GuTexVert *v = (GuTexVert *)sceGuGetMemory(N * N * 6 * sizeof(GuTexVert));
    int idx = 0;
    for (int gz = 0; gz < N; gz++) {
        for (int gx = 0; gx < N; gx++) {
            float ax = x0 + gx * step, bx = ax + step;
            float az = z0 + gz * step, bz = az + step;
            float u1 = ax * uv_scale + u_off, u2 = bx * uv_scale + u_off;
            float v1 = az * uv_scale + v_off, v2 = bz * uv_scale + v_off;
            v[idx++] = (GuTexVert){u1, v1, sea[reg], ax, 0.0f, az};
            v[idx++] = (GuTexVert){u2, v1, sea[reg], bx, 0.0f, az};
            v[idx++] = (GuTexVert){u2, v2, sea[reg], bx, 0.0f, bz};
            v[idx++] = (GuTexVert){u1, v1, sea[reg], ax, 0.0f, az};
            v[idx++] = (GuTexVert){u2, v2, sea[reg], bx, 0.0f, bz};
            v[idx++] = (GuTexVert){u1, v2, sea[reg], ax, 0.0f, bz};
        }
    }
    sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, idx, 0, v);
    sceGuDisable(GU_TEXTURE_2D);
}

void gfx_draw_box(float cx, float cy, float cz, float sx, float sy, float sz, float yaw, uint32_t col) {
    float hx = sx * 0.5f, hy = sy * 0.5f, hz = sz * 0.5f;
    Vec3f base = {cx, cy, cz};
    Vec3f p[8] = {
        {-hx, -hy, -hz}, { hx, -hy, -hz}, { hx, -hy,  hz}, {-hx, -hy,  hz},
        {-hx,  hy, -hz}, { hx,  hy, -hz}, { hx,  hy,  hz}, {-hx,  hy,  hz}
    };
    for (int i = 0; i < 8; i++) p[i] = vadd(base, rot_y(p[i], yaw));

    uint32_t c_top  = shade_col(col, 1.15f);
    uint32_t c_s1   = shade_col(col, 0.90f);
    uint32_t c_s2   = shade_col(col, 0.75f);

    draw_quad_3d(p[4], p[5], p[6], p[7], c_top);
    draw_quad_3d(p[0], p[1], p[5], p[4], c_s1);
    draw_quad_3d(p[1], p[2], p[6], p[5], c_s2);
    draw_quad_3d(p[2], p[3], p[7], p[6], c_s1);
    draw_quad_3d(p[3], p[0], p[4], p[7], c_s2);
}

void gfx_draw_ship(float wx, float wz, float yaw, float scale, uint32_t hull_col, uint32_t sail_col,
                   int ship_class, int upg_hull, int upg_sails, int upg_cannons) {
    float len = (18.0f + ship_class * 5.0f) * scale;
    float wid = (8.0f + ship_class * 2.0f) * scale;
    float hgt = (4.5f + ship_class * 1.0f) * scale;
    Vec3f base = {wx, 0.0f, wz};

    /* Main Hull */
    gfx_draw_box(wx, hgt * 0.5f, wz, len * 0.8f, hgt, wid, yaw, hull_col);

    /* Visual Hull Upgrade: Metallic/Gold Armor Trim */
    if (upg_hull >= 2) {
        uint32_t trim = (upg_hull >= 4) ? COL_RGB(235, 195, 65) : COL_RGB(145, 155, 165);
        gfx_draw_box(wx, hgt * 0.82f, wz, len * 0.82f, 1.1f * scale, wid * 1.06f, yaw, trim);
    }

    /* Visual Cannon Upgrade: Visible 3D Cannon Barrels along the sides */
    int num_cannons = (upg_cannons >= 4) ? 3 : ((upg_cannons >= 2) ? 2 : 1);
    for (int c = 0; c < num_cannons; c++) {
        float ox = (c - (num_cannons - 1) * 0.5f) * (len * 0.25f);
        Vec3f cl = vadd(base, rot_y((Vec3f){ox, hgt * 0.7f, -wid * 0.55f}, yaw));
        Vec3f cr = vadd(base, rot_y((Vec3f){ox, hgt * 0.7f,  wid * 0.55f}, yaw));
        gfx_draw_box(cl.x, cl.y, cl.z, 1.2f * scale, 1.2f * scale, 2.8f * scale, yaw, COL_RGB(45, 48, 55));
        gfx_draw_box(cr.x, cr.y, cr.z, 1.2f * scale, 1.2f * scale, 2.8f * scale, yaw, COL_RGB(45, 48, 55));
    }

    /* Pointed Bow */
    Vec3f bow_tip = vadd(base, rot_y((Vec3f){len * 0.72f, hgt * 0.9f, 0.0f}, yaw));
    Vec3f bow_l   = vadd(base, rot_y((Vec3f){len * 0.40f, hgt, -wid * 0.5f}, yaw));
    Vec3f bow_r   = vadd(base, rot_y((Vec3f){len * 0.40f, hgt,  wid * 0.5f}, yaw));
    Vec3f bow_b   = vadd(base, rot_y((Vec3f){len * 0.40f, 0.2f, 0.0f}, yaw));
    draw_tri_3d(bow_tip, bow_l, bow_r, shade_col(hull_col, 1.1f));
    draw_tri_3d(bow_tip, bow_l, bow_b, shade_col(hull_col, 0.8f));
    draw_tri_3d(bow_tip, bow_r, bow_b, shade_col(hull_col, 0.7f));

    /* Masts & Billowing Sails (Visual Sail Upgrade changes sail accent) */
    int masts = ship_class + 1;
    uint32_t mast_col = COL_RGB(88, 56, 32);
    uint32_t final_sail = (upg_sails >= 4) ? COL_RGB(255, 225, 130) : sail_col;
    for (int m = 0; m < masts; m++) {
        float ox = (m == 0) ? 0.0f : ((m == 1) ? -len * 0.28f : len * 0.28f);
        Vec3f mp = vadd(base, rot_y((Vec3f){ox, hgt + 9.0f * scale, 0.0f}, yaw));
        gfx_draw_box(mp.x, mp.y, mp.z, 1.4f * scale, 18.0f * scale, 1.4f * scale, yaw, mast_col);

        float sw = wid * (0.85f + upg_sails * 0.04f);
        Vec3f s1 = vadd(base, rot_y((Vec3f){ox + 1.4f * scale, hgt + 16.0f * scale, -sw}, yaw));
        Vec3f s2 = vadd(base, rot_y((Vec3f){ox + 1.4f * scale, hgt + 16.0f * scale,  sw}, yaw));
        Vec3f s3 = vadd(base, rot_y((Vec3f){ox + 3.2f * scale, hgt + 5.0f * scale,   sw}, yaw));
        Vec3f s4 = vadd(base, rot_y((Vec3f){ox + 3.2f * scale, hgt + 5.0f * scale,  -sw}, yaw));
        draw_quad_3d(s1, s2, s3, s4, final_sail);
    }
}

void gfx_draw_house(float wx, float wy, float wz, float yaw, uint32_t wall, uint32_t roof) {
    gfx_draw_box(wx, wy + 6.0f, wz, 14.0f, 12.0f, 12.0f, yaw, wall);
    Vec3f base = {wx, wy + 12.0f, wz};
    Vec3f peak = {wx, wy + 19.0f, wz};
    Vec3f c[4] = {
        vadd(base, rot_y((Vec3f){-8, 0, -7}, yaw)),
        vadd(base, rot_y((Vec3f){ 8, 0, -7}, yaw)),
        vadd(base, rot_y((Vec3f){ 8, 0,  7}, yaw)),
        vadd(base, rot_y((Vec3f){-8, 0,  7}, yaw))
    };
    draw_tri_3d(c[0], c[1], peak, roof);
    draw_tri_3d(c[1], c[2], peak, shade_col(roof, 0.85f));
    draw_tri_3d(c[2], c[3], peak, roof);
    draw_tri_3d(c[3], c[0], peak, shade_col(roof, 0.85f));
}

void gfx_draw_palm(float wx, float wy, float wz) {
    gfx_draw_box(wx, wy + 7.0f, wz, 2.2f, 14.0f, 2.2f, 0.0f, COL_RGB(128, 86, 48));
    uint32_t leaf = COL_RGB(42, 154, 58);
    Vec3f top = {wx, wy + 14.5f, wz};
    for (int i = 0; i < 4; i++) {
        float a = i * 1.57f;
        Vec3f tip = {wx + cosf(a) * 9.0f, wy + 11.5f, wz + sinf(a) * 9.0f};
        Vec3f mid = {wx + cosf(a + 0.35f) * 5.0f, wy + 15.0f, wz + sinf(a + 0.35f) * 5.0f};
        draw_tri_3d(top, mid, tip, leaf);
    }
}

void gfx_draw_island(const Island *isl, float cam_x, float cam_z) {
    float dx = isl->x - cam_x;
    float dz = isl->y - cam_z;
    if (dx * dx + dz * dz > 750.0f * 750.0f) return;

    uint32_t sand = COL_RGB(224, 198, 138);
    uint32_t land = COL_RGB(96, 154, 68);
    uint32_t peak = COL_RGB(68, 114, 48);
    if (isl->region == REGION_SE) {
        sand = COL_RGB(96, 86, 90);
        land = COL_RGB(68, 56, 62);
        peak = COL_RGB(218, 82, 34);
    }

    float r = isl->radius;
    float h = isl->is_major ? 28.0f : 13.0f;
    int segs = 10;
    float step = 6.28318f / (float)segs;

    for (int i = 0; i < segs; i++) {
        float a1 = i * step, a2 = (i + 1) * step;
        Vec3f b1 = {isl->x + cosf(a1) * r, 0.4f, isl->y + sinf(a1) * r};
        Vec3f b2 = {isl->x + cosf(a2) * r, 0.4f, isl->y + sinf(a2) * r};
        Vec3f m1 = {isl->x + cosf(a1) * r * 0.62f, h * 0.55f, isl->y + sinf(a1) * r * 0.62f};
        Vec3f m2 = {isl->x + cosf(a2) * r * 0.62f, h * 0.55f, isl->y + sinf(a2) * r * 0.62f};
        draw_quad_3d(b1, b2, m2, m1, sand);

        if (isl->geo == GEO_RING_ATOLL || isl->geo == GEO_CALDERA_RING) {
            Vec3f in1 = {isl->x + cosf(a1) * r * 0.35f, 1.0f, isl->y + sinf(a1) * r * 0.35f};
            Vec3f in2 = {isl->x + cosf(a2) * r * 0.35f, 1.0f, isl->y + sinf(a2) * r * 0.35f};
            draw_quad_3d(m1, m2, in2, in1, land);
        } else {
            Vec3f top = {isl->x, h, isl->y};
            draw_tri_3d(m1, m2, top, (isl->geo == GEO_VOLCANIC_PEAK) ? peak : land);
        }
    }

    if (isl->has_village) {
        gfx_draw_house(isl->x + r * 0.3f, h * 0.45f, isl->y - r * 0.2f, 0.4f,
                       COL_RGB(220, 204, 178), COL_RGB(168, 52, 42));
    }
    if (isl->base_settled) {
        gfx_draw_box(isl->x, h + 10.0f, isl->y, 8.0f, 20.0f, 8.0f, 0.0f, COL_RGB(124, 84, 48));
        gfx_draw_box(isl->x + 5.0f, h + 22.0f, isl->y, 10.0f, 6.0f, 1.5f, 0.0f, COL_RGB(16, 185, 129));
    }
}

/* Articulated 3D Character with animated arms/legs, visible sword/gun & visual upgrade tiers */
void gfx_draw_pirate(float wx, float wy, float wz, float yaw, float walk_phase,
                     uint32_t skin, uint32_t coat, uint32_t hat,
                     int sword_tier, int gun_tier, int outfit_tier,
                     float swing_anim, bool is_ranged) {
    Vec3f base = {wx, wy, wz};
    float leg_swing = sinf(walk_phase) * 2.4f;
    float arm_swing = -leg_swing;
    uint32_t pants = COL_RGB(48, 42, 38);

    /* Animated Left & Right Legs */
    Vec3f ll = vadd(base, rot_y((Vec3f){ leg_swing, 2.2f, -1.4f}, yaw));
    Vec3f rl = vadd(base, rot_y((Vec3f){-leg_swing, 2.2f,  1.4f}, yaw));
    gfx_draw_box(ll.x, ll.y, ll.z, 1.8f, 4.4f, 1.8f, yaw, pants);
    gfx_draw_box(rl.x, rl.y, rl.z, 1.8f, 4.4f, 1.8f, yaw, pants);

    /* Torso (Coat) */
    gfx_draw_box(wx, wy + 6.8f, wz, 3.4f, 5.2f, 4.6f, yaw, coat);

    /* Outfit Visual Upgrades (Gold Trim & Pauldrons) */
    if (outfit_tier >= 1) {
        uint32_t trim = (outfit_tier >= 2) ? COL_RGB(245, 205, 65) : COL_RGB(190, 160, 85);
        gfx_draw_box(wx, wy + 9.2f, wz, 3.8f, 1.2f, 6.2f, yaw, trim); /* Shoulder pauldrons */
    }

    /* Animated Left Arm (holds Flintlock/Blunderbuss if ranged or player) */
    Vec3f la = vadd(base, rot_y((Vec3f){arm_swing * 0.7f, 6.8f, -3.2f}, yaw));
    gfx_draw_box(la.x, la.y, la.z, 1.6f, 4.4f, 1.6f, yaw, coat);
    if (is_ranged || gun_tier >= 0) {
        float gun_len = 3.5f + gun_tier * 1.2f;
        uint32_t gun_col = (gun_tier >= 2) ? COL_RGB(195, 165, 65) : COL_RGB(75, 78, 86);
        Vec3f gp = vadd(la, rot_y((Vec3f){gun_len * 0.5f, -0.4f, 0.0f}, yaw));
        gfx_draw_box(gp.x, gp.y, gp.z, gun_len, 1.0f, 1.0f, yaw, gun_col);
    }

    /* Animated Right Arm + Visible 3D Sword (for melee & player) */
    float sw_fwd = (swing_anim > 0.0f) ? (3.5f * sinf(swing_anim * 15.0f)) : (arm_swing * 0.7f);
    Vec3f ra = vadd(base, rot_y((Vec3f){sw_fwd, 6.8f, 3.2f}, yaw));
    gfx_draw_box(ra.x, ra.y, ra.z, 1.6f, 4.4f, 1.6f, yaw, coat);

    if (!is_ranged) {
        float blade_len = 6.5f + sword_tier * 2.2f;
        uint32_t blade_col = (sword_tier == 0) ? COL_RGB(170, 165, 160)
                           : ((sword_tier == 1) ? COL_RGB(230, 240, 255) : COL_RGB(100, 245, 255));
        uint32_t hilt_col  = (sword_tier >= 1) ? COL_RGB(240, 195, 55) : COL_RGB(90, 58, 32);
        float sw_yaw = yaw + ((swing_anim > 0.0f) ? (1.1f - swing_anim * 8.0f) : 0.0f);

        Vec3f hilt  = vadd(ra, rot_y((Vec3f){1.8f, 0.0f, 0.0f}, sw_yaw));
        Vec3f blade = vadd(ra, rot_y((Vec3f){2.2f + blade_len * 0.5f, 0.4f, 0.0f}, sw_yaw));
        gfx_draw_box(hilt.x, hilt.y, hilt.z, 1.2f, 2.2f, 1.2f, sw_yaw, hilt_col);
        gfx_draw_box(blade.x, blade.y, blade.z, blade_len, 0.8f, 0.5f, sw_yaw, blade_col);
    }

    /* Head & Hat (Admiral Plume for Outfit Tier 2) */
    gfx_draw_box(wx, wy + 11.2f, wz, 3.4f, 3.4f, 3.4f, yaw, skin);
    gfx_draw_box(wx, wy + 13.5f, wz, 5.8f, 1.6f, 5.8f, yaw, hat);
    if (outfit_tier >= 2) {
        gfx_draw_box(wx, wy + 15.2f, wz, 2.0f, 2.2f, 2.0f, yaw, COL_RGB(245, 210, 65));
    }
}

/* ================= 2000s-STYLE 2D HARDWARE UI ================= */

void gfx_begin_2d(void) {
    sceGuDisable(GU_DEPTH_TEST);
    sceGuDisable(GU_TEXTURE_2D);
    sceGuEnable(GU_BLEND);
    sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
}

void gfx_rect_2d(int x, int y, int w, int h, uint32_t col) {
    if (w <= 0 || h <= 0) return;
    GuVert *v = (GuVert *)sceGuGetMemory(2 * sizeof(GuVert));
    v[0].color = col; v[0].x = (float)x;       v[0].y = (float)y;       v[0].z = 0.0f;
    v[1].color = col; v[1].x = (float)(x + w); v[1].y = (float)(y + h); v[1].z = 0.0f;
    sceGuDrawArray(GU_SPRITES, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_2D, 2, 0, v);
}

void gfx_grad_rect_2d(int x, int y, int w, int h, uint32_t col_top, uint32_t col_bot) {
    if (w <= 0 || h <= 0) return;
    GuVert *v = (GuVert *)sceGuGetMemory(6 * sizeof(GuVert));
    v[0] = (GuVert){col_top, (float)x,       (float)y,       0.0f};
    v[1] = (GuVert){col_top, (float)(x + w), (float)y,       0.0f};
    v[2] = (GuVert){col_bot, (float)(x + w), (float)(y + h), 0.0f};
    v[3] = (GuVert){col_top, (float)x,       (float)y,       0.0f};
    v[4] = (GuVert){col_bot, (float)(x + w), (float)(y + h), 0.0f};
    v[5] = (GuVert){col_bot, (float)x,       (float)(y + h), 0.0f};
    sceGuDrawArray(GU_TRIANGLES, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_2D, 6, 0, v);
}

void gfx_panel_2d(int x, int y, int w, int h, uint32_t top_col, uint32_t bot_col, uint32_t border_col) {
    /* Drop shadow */
    gfx_rect_2d(x + 3, y + 3, w, h, COL_RGBA(0, 0, 0, 125));
    /* Gradient interior */
    gfx_grad_rect_2d(x, y, w, h, top_col, bot_col);
    /* Beveled metallic border */
    gfx_rect_2d(x, y, w, 2, border_col);
    gfx_rect_2d(x, y + h - 2, w, 2, shade_col(border_col, 0.65f));
    gfx_rect_2d(x, y, 2, h, border_col);
    gfx_rect_2d(x + w - 2, y, 2, h, shade_col(border_col, 0.65f));
}

void gfx_line_2d(int x1, int y1, int x2, int y2, uint32_t col) {
    GuVert *v = (GuVert *)sceGuGetMemory(2 * sizeof(GuVert));
    v[0].color = col; v[0].x = (float)x1; v[0].y = (float)y1; v[0].z = 0.0f;
    v[1].color = col; v[1].x = (float)x2; v[1].y = (float)y2; v[1].z = 0.0f;
    sceGuDrawArray(GU_LINES, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_2D, 2, 0, v);
}

void gfx_text_2d(int x, int y, const char *str, int scale, uint32_t col) {
    int cx = x;
    for (int i = 0; str[i] != '\0'; i++) {
        unsigned char c = (unsigned char)toupper((unsigned char)str[i]);
        if (c == '\n') { cx = x; y += 9 * scale; continue; }
        if (c < 32 || c > 95) c = '?';
        const uint8_t *glyph = FONT5X7[c - 32];
        for (int col_i = 0; col_i < 5; col_i++) {
            uint8_t bits = glyph[col_i];
            if (!bits) continue;
            for (int row = 0; row < 7; row++) {
                if (bits & (1 << row)) {
                    gfx_rect_2d(cx + col_i * scale, y + row * scale, scale, scale, col);
                }
            }
        }
        cx += 6 * scale;
    }
}

void gfx_text_shadow_2d(int x, int y, const char *str, int scale, uint32_t col) {
    gfx_text_2d(x + 1, y + 1, str, scale, COL_RGBA(0, 0, 0, 190));
    gfx_text_2d(x, y, str, scale, col);
}

void gfx_health_bar_2d(int x, int y, int w, int h, int hp, int max_hp) {
    if (max_hp <= 0) return;
    if (hp < 0) hp = 0;
    if (hp > max_hp) hp = max_hp;
    gfx_rect_2d(x - 1, y - 1, w + 2, h + 2, COL_RGB(220, 190, 95));
    gfx_grad_rect_2d(x, y, w, h, COL_RGB(60, 15, 18), COL_RGB(35, 10, 12));
    int fill_w = (w * hp) / max_hp;
    uint32_t c1 = (hp * 3 > max_hp * 2) ? COL_RGB(72, 232, 138)
                : ((hp * 3 > max_hp) ? COL_RGB(255, 220, 65) : COL_RGB(245, 95, 80));
    uint32_t c2 = shade_col(c1, 0.65f);
    gfx_grad_rect_2d(x, y, fill_w, h, c1, c2);
}
