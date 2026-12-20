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

static uint32_t __attribute__((aligned(16))) g_textures[TEX_COUNT][TEX_SZ * TEX_SZ];
static Vec3f g_cam_eye, g_cam_fwd, g_cam_right, g_cam_up;
static int g_bound_tex = -2;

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
    uint32_t rng = 13379001u;
    for (int y = 0; y < TEX_SZ; y++) {
        for (int x = 0; x < TEX_SZ; x++) {
            float fx = (float)x / (float)TEX_SZ * 6.28318f;
            float fy = (float)y / (float)TEX_SZ * 6.28318f;
            int idx = y * TEX_SZ + x;

            /* 0: Cel-shaded Stylized Water (Wind Waker ripples) */
            float w = sinf(fx * 2.0f + sinf(fy * 2.0f)) * 0.5f + cosf(fy * 3.0f - fx) * 0.5f;
            int wv = (w > 0.52f) ? 250 : ((w > 0.0f) ? 215 : 175);
            g_textures[TEX_WATER][idx] = COL_RGB(wv - 10, wv, wv);

            /* 1: Sand Grain */
            rng = rng * 1664525u + 1013904223u;
            int sn = (int)((rng >> 24) & 31) - 16;
            int sv = 228 + sn; if (sv > 255) sv = 255;
            g_textures[TEX_SAND][idx] = COL_RGB(sv, sv - 6, sv - 18);

            /* 2: Stylized Grass */
            rng = rng * 1664525u + 1013904223u;
            int gn = (int)((rng >> 24) & 31) - 16;
            int gv = 212 + gn + (((x + y) & 7) == 0 ? 18 : 0); if (gv > 255) gv = 255;
            g_textures[TEX_GRASS][idx] = COL_RGB(gv - 20, gv, gv - 24);

            /* 3: Ship/House Wood Planks */
            int plank = ((y % 16) == 0 || (y % 16) == 15) ? 135 : (215 + (int)(sinf(fx * 6.0f + (float)(y / 16)) * 14.0f));
            if ((x % 32) == 0 && ((y / 16) % 2 == 0)) plank -= 40;
            g_textures[TEX_WOOD][idx] = COL_RGB(plank, plank - 12, plank - 24);

            /* 4: Woven Ship Sail Canvas with subtle horizontal stitching */
            int sail = ((y % 16) == 0) ? 185 : (((x + y) & 3) == 0 ? 238 : 248);
            g_textures[TEX_SAIL][idx] = COL_RGB(sail, sail - 4, sail - 10);

            /* 5: Pirate Coat Fabric Weave + Gold Buttons/Trim */
            int fab = (((x ^ y) & 3) == 0) ? 205 : 232;
            if (x >= 29 && x <= 34 && (y % 16) >= 6 && (y % 16) <= 10) fab = 255; /* Center button line */
            g_textures[TEX_FABRIC][idx] = COL_RGB(fab, fab, fab);

            /* 6: Village Stone / Plaster Wall */
            int brick_row = y / 12;
            int bx = (x + (brick_row & 1) * 16) % 32;
            int by = y % 12;
            int st = (bx == 0 || by == 0) ? 150 : (225 + (int)((rng >> 25) & 15) - 8);
            if (st > 255) st = 255;
            g_textures[TEX_STONE][idx] = COL_RGB(st, st - 4, st - 10);

            /* 7: Terracotta Roof Tiles */
            int ty = y % 10;
            int tx = (x + (y / 10) * 6) % 12;
            int rf = (ty == 0 || tx == 0) ? 140 : (225 - ty * 5);
            g_textures[TEX_ROOF][idx] = COL_RGB(rf, rf - 8, rf - 8);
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
    sceGuDisable(GU_TEXTURE_2D); g_bound_tex = -1;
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
    sceGuDisable(GU_TEXTURE_2D); g_bound_tex = -1;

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

static void bind_texture(int tex_id) {
    if (tex_id == g_bound_tex) return;
    if (tex_id < 0 || tex_id >= TEX_COUNT) {
        sceGuDisable(GU_TEXTURE_2D);
        g_bound_tex = -1;
        return;
    }
    if (g_bound_tex < 0) sceGuEnable(GU_TEXTURE_2D);
    sceGuTexMode(GU_PSM_8888, 0, 0, 0);
    sceGuTexImage(0, TEX_SZ, TEX_SZ, TEX_SZ, g_textures[tex_id]);
    sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA);
    sceGuTexFilter(GU_LINEAR, GU_LINEAR);
    sceGuTexWrap(GU_REPEAT, GU_REPEAT);
    g_bound_tex = tex_id;
}

static void draw_tri_3d(Vec3f a, Vec3f b, Vec3f c, uint32_t col) {
    GuVert *v = (GuVert *)sceGuGetMemory(3 * sizeof(GuVert));
    v[0] = (GuVert){col, a.x, a.y, a.z};
    v[1] = (GuVert){col, b.x, b.y, b.z};
    v[2] = (GuVert){col, c.x, c.y, c.z};
    sceGumDrawArray(GU_TRIANGLES, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 3, 0, v);
}

static void draw_quad_3d(Vec3f a, Vec3f b, Vec3f c, Vec3f d, uint32_t col) {
    GuVert *v = (GuVert *)sceGuGetMemory(6 * sizeof(GuVert));
    v[0] = (GuVert){col, a.x, a.y, a.z};
    v[1] = (GuVert){col, b.x, b.y, b.z};
    v[2] = (GuVert){col, c.x, c.y, c.z};
    v[3] = (GuVert){col, a.x, a.y, a.z};
    v[4] = (GuVert){col, c.x, c.y, c.z};
    v[5] = (GuVert){col, d.x, d.y, d.z};
    sceGumDrawArray(GU_TRIANGLES, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 6, 0, v);
}

static void draw_tex_quad_3d(Vec3f a, Vec3f b, Vec3f c, Vec3f d, uint32_t col, float uv) {
    GuTexVert *v = (GuTexVert *)sceGuGetMemory(6 * sizeof(GuTexVert));
    v[0] = (GuTexVert){0.0f, 0.0f, col, a.x, a.y, a.z};
    v[1] = (GuTexVert){uv,   0.0f, col, b.x, b.y, b.z};
    v[2] = (GuTexVert){uv,   uv,   col, c.x, c.y, c.z};
    v[3] = (GuTexVert){0.0f, 0.0f, col, a.x, a.y, a.z};
    v[4] = (GuTexVert){uv,   uv,   col, c.x, c.y, c.z};
    v[5] = (GuTexVert){0.0f, uv,   col, d.x, d.y, d.z};
    sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 6, 0, v);
}

static Vec3f rot_y(Vec3f p, float yaw) {
    float c = cosf(yaw), s = sinf(yaw);
    return (Vec3f){ p.x * c - p.z * s, p.y, p.x * s + p.z * c };
}

static Vec3f vadd(Vec3f a, Vec3f b) {
    return (Vec3f){ a.x + b.x, a.y + b.y, a.z + b.z };
}

/* Cel-Shaded 3D Box with optional Texture + Crisp Toon Ink Outline */
void gfx_draw_cel_box(float cx, float cy, float cz, float sx, float sy, float sz,
                      float yaw, uint32_t col, int tex_id, bool outline) {
    float hx = sx * 0.5f, hy = sy * 0.5f, hz = sz * 0.5f;
    Vec3f base = {cx, cy, cz};
    Vec3f p[8] = {
        {-hx, -hy, -hz}, { hx, -hy, -hz}, { hx, -hy,  hz}, {-hx, -hy,  hz},
        {-hx,  hy, -hz}, { hx,  hy, -hz}, { hx,  hy,  hz}, {-hx,  hy,  hz}
    };
    for (int i = 0; i < 8; i++) p[i] = vadd(base, rot_y(p[i], yaw));

    /* Bold 2-tone Cel-Shading */
    uint32_t c_top = shade_col(col, 1.18f);
    uint32_t c_lit = shade_col(col, 1.00f);
    uint32_t c_shd = shade_col(col, 0.62f);

    if (tex_id >= 0) {
        bind_texture(tex_id);
        draw_tex_quad_3d(p[4], p[5], p[6], p[7], c_top, 1.0f);
        draw_tex_quad_3d(p[0], p[1], p[5], p[4], c_lit, 1.0f);
        draw_tex_quad_3d(p[1], p[2], p[6], p[5], c_shd, 1.0f);
        draw_tex_quad_3d(p[2], p[3], p[7], p[6], c_lit, 1.0f);
        draw_tex_quad_3d(p[3], p[0], p[4], p[7], c_shd, 1.0f);
        sceGuDisable(GU_TEXTURE_2D); g_bound_tex = -1;
    } else {
        draw_quad_3d(p[4], p[5], p[6], p[7], c_top);
        draw_quad_3d(p[0], p[1], p[5], p[4], c_lit);
        draw_quad_3d(p[1], p[2], p[6], p[5], c_shd);
        draw_quad_3d(p[2], p[3], p[7], p[6], c_lit);
        draw_quad_3d(p[3], p[0], p[4], p[7], c_shd);
    }

    /* Toon Cel-Shading Dark Ink Edge Contour */
    if (outline) {
        uint32_t ink = COL_RGB(16, 16, 22);
        GuVert *e = (GuVert *)sceGuGetMemory(24 * sizeof(GuVert));
        int k = 0;
        const int pairs[12][2] = {
            {0,1},{1,2},{2,3},{3,0},{4,5},{5,6},{6,7},{7,4},{0,4},{1,5},{2,6},{3,7}
        };
        for (int i = 0; i < 12; i++) {
            Vec3f a = p[pairs[i][0]], b = p[pairs[i][1]];
            e[k++] = (GuVert){ink, a.x, a.y, a.z};
            e[k++] = (GuVert){ink, b.x, b.y, b.z};
        }
        sceGumDrawArray(GU_LINES, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 24, 0, e);
    }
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
    sceGuDisable(GU_TEXTURE_2D); g_bound_tex = -1;
}

void gfx_draw_ocean(float center_x, float center_z, RegionId reg, float time_sec) {
    uint32_t sea[4] = {
        COL_RGB(34, 162, 184), COL_RGB(32, 112, 178), COL_RGB(34, 132, 130), COL_RGB(64, 68, 102)
    };
    bind_texture(TEX_WATER);
    const int N = 8;
    float step = 95.0f;
    float span = step * (float)N;
    float x0 = center_x - span * 0.5f;
    float z0 = center_z - span * 0.5f;
    float u_off = time_sec * 0.14f;
    float v_off = time_sec * 0.09f;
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
    sceGuDisable(GU_TEXTURE_2D); g_bound_tex = -1;
}

void gfx_draw_ship(float wx, float wz, float yaw, float scale, uint32_t hull_col, uint32_t sail_col,
                   int ship_class, int upg_hull, int upg_sails, int upg_cannons) {
    float len = (18.0f + ship_class * 5.0f) * scale;
    float wid = (8.0f + ship_class * 2.0f) * scale;
    float hgt = (4.5f + ship_class * 1.0f) * scale;
    Vec3f base = {wx, 0.0f, wz};

    /* Textured Wood Plank Hull + Cabin */
    gfx_draw_cel_box(wx, hgt * 0.5f, wz, len * 0.8f, hgt, wid, yaw, hull_col, TEX_WOOD, true);
    Vec3f cab = vadd(base, rot_y((Vec3f){-len * 0.25f, hgt + 1.8f * scale, 0.0f}, yaw));
    gfx_draw_cel_box(cab.x, cab.y, cab.z, len * 0.28f, 3.2f * scale, wid * 0.9f, yaw, shade_col(hull_col, 1.1f), TEX_WOOD, true);

    if (upg_hull >= 2) {
        uint32_t trim = (upg_hull >= 4) ? COL_RGB(245, 200, 65) : COL_RGB(155, 165, 175);
        gfx_draw_cel_box(wx, hgt * 0.84f, wz, len * 0.82f, 1.1f * scale, wid * 1.06f, yaw, trim, -1, true);
    }

    int num_cannons = (upg_cannons >= 4) ? 3 : ((upg_cannons >= 2) ? 2 : 1);
    for (int c = 0; c < num_cannons; c++) {
        float ox = (c - (num_cannons - 1) * 0.5f) * (len * 0.25f);
        Vec3f cl = vadd(base, rot_y((Vec3f){ox, hgt * 0.72f, -wid * 0.55f}, yaw));
        Vec3f cr = vadd(base, rot_y((Vec3f){ox, hgt * 0.72f,  wid * 0.55f}, yaw));
        gfx_draw_cel_box(cl.x, cl.y, cl.z, 1.2f * scale, 1.2f * scale, 2.8f * scale, yaw, COL_RGB(48, 52, 60), -1, true);
        gfx_draw_cel_box(cr.x, cr.y, cr.z, 1.2f * scale, 1.2f * scale, 2.8f * scale, yaw, COL_RGB(48, 52, 60), -1, true);
    }

    Vec3f bow_tip = vadd(base, rot_y((Vec3f){len * 0.72f, hgt * 0.9f, 0.0f}, yaw));
    Vec3f bow_l   = vadd(base, rot_y((Vec3f){len * 0.40f, hgt, -wid * 0.5f}, yaw));
    Vec3f bow_r   = vadd(base, rot_y((Vec3f){len * 0.40f, hgt,  wid * 0.5f}, yaw));
    Vec3f bow_b   = vadd(base, rot_y((Vec3f){len * 0.40f, 0.2f, 0.0f}, yaw));
    draw_tri_3d(bow_tip, bow_l, bow_r, shade_col(hull_col, 1.1f));
    draw_tri_3d(bow_tip, bow_l, bow_b, shade_col(hull_col, 0.8f));
    draw_tri_3d(bow_tip, bow_r, bow_b, shade_col(hull_col, 0.65f));

    int masts = ship_class + 1;
    uint32_t final_sail = (upg_sails >= 4) ? COL_RGB(255, 228, 132) : sail_col;
    for (int m = 0; m < masts; m++) {
        float ox = (m == 0) ? 0.0f : ((m == 1) ? -len * 0.28f : len * 0.28f);
        Vec3f mp = vadd(base, rot_y((Vec3f){ox, hgt + 9.0f * scale, 0.0f}, yaw));
        gfx_draw_cel_box(mp.x, mp.y, mp.z, 1.4f * scale, 18.0f * scale, 1.4f * scale, yaw, COL_RGB(95, 62, 34), TEX_WOOD, true);

        float sw = wid * (0.85f + upg_sails * 0.04f);
        Vec3f s1 = vadd(base, rot_y((Vec3f){ox + 1.4f * scale, hgt + 16.0f * scale, -sw}, yaw));
        Vec3f s2 = vadd(base, rot_y((Vec3f){ox + 1.4f * scale, hgt + 16.0f * scale,  sw}, yaw));
        Vec3f s3 = vadd(base, rot_y((Vec3f){ox + 3.4f * scale, hgt + 5.0f * scale,   sw}, yaw));
        Vec3f s4 = vadd(base, rot_y((Vec3f){ox + 3.4f * scale, hgt + 5.0f * scale,  -sw}, yaw));
        bind_texture(TEX_SAIL);
        draw_tex_quad_3d(s1, s2, s3, s4, final_sail, 1.0f);
        sceGuDisable(GU_TEXTURE_2D); g_bound_tex = -1;
    }
}

void gfx_draw_house(float wx, float wy, float wz, float yaw, uint32_t wall_tint, uint32_t roof_tint) {
    Vec3f base = {wx, wy, wz};
    /* Stone Wall Body + Timber Corner Beams + Door + Warm Window */
    gfx_draw_cel_box(wx, wy + 6.0f, wz, 14.0f, 12.0f, 12.0f, yaw, wall_tint, TEX_STONE, true);
    Vec3f door = vadd(base, rot_y((Vec3f){7.2f, 3.5f, 0.0f}, yaw));
    gfx_draw_cel_box(door.x, door.y, door.z, 0.8f, 6.8f, 3.6f, yaw, COL_RGB(108, 66, 36), TEX_WOOD, true);
    Vec3f win  = vadd(base, rot_y((Vec3f){7.2f, 7.5f, 3.8f}, yaw));
    gfx_draw_cel_box(win.x, win.y, win.z, 0.8f, 2.8f, 2.6f, yaw, COL_RGB(255, 224, 115), -1, true);

    /* Textured Terracotta Pitched Roof */
    Vec3f rb = {wx, wy + 12.0f, wz};
    Vec3f peak = {wx, wy + 19.5f, wz};
    Vec3f c[4] = {
        vadd(rb, rot_y((Vec3f){-8.5f, 0, -7.5f}, yaw)),
        vadd(rb, rot_y((Vec3f){ 8.5f, 0, -7.5f}, yaw)),
        vadd(rb, rot_y((Vec3f){ 8.5f, 0,  7.5f}, yaw)),
        vadd(rb, rot_y((Vec3f){-8.5f, 0,  7.5f}, yaw))
    };
    bind_texture(TEX_ROOF);
    GuTexVert *rv = (GuTexVert *)sceGuGetMemory(12 * sizeof(GuTexVert));
    int k = 0;
    for (int i = 0; i < 4; i++) {
        Vec3f a = c[i], b = c[(i + 1) & 3];
        uint32_t rc = (i & 1) ? shade_col(roof_tint, 0.72f) : roof_tint;
        rv[k++] = (GuTexVert){0.0f, 1.0f, rc, a.x, a.y, a.z};
        rv[k++] = (GuTexVert){1.0f, 1.0f, rc, b.x, b.y, b.z};
        rv[k++] = (GuTexVert){0.5f, 0.0f, rc, peak.x, peak.y, peak.z};
    }
    sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 12, 0, rv);
    sceGuDisable(GU_TEXTURE_2D); g_bound_tex = -1;
}

void gfx_draw_palm(float wx, float wy, float wz) {
    gfx_draw_cel_box(wx, wy + 7.0f, wz, 2.2f, 14.0f, 2.2f, 0.0f, COL_RGB(132, 88, 50), TEX_WOOD, true);
    uint32_t leaf = COL_RGB(48, 162, 62);
    Vec3f top = {wx, wy + 14.5f, wz};
    for (int i = 0; i < 5; i++) {
        float a = i * 1.2566f;
        Vec3f tip = {wx + cosf(a) * 9.5f, wy + 11.2f, wz + sinf(a) * 9.5f};
        Vec3f mid = {wx + cosf(a + 0.35f) * 5.0f, wy + 15.2f, wz + sinf(a + 0.35f) * 5.0f};
        draw_tri_3d(top, mid, tip, (i & 1) ? shade_col(leaf, 0.78f) : leaf);
    }
}

void gfx_draw_grass_field(uint32_t seed, float time_sec) {
    const int COUNT = 20;
    GuVert *v = (GuVert *)sceGuGetMemory(COUNT * 6 * sizeof(GuVert));
    int k = 0;
    uint32_t rng = seed;
    uint32_t g1 = COL_RGB(74, 172, 58);
    uint32_t g2 = COL_RGB(54, 136, 44);
    for (int i = 0; i < COUNT; i++) {
        rng = rng * 1664525u + 1013904223u;
        float gx = (float)((int)((rng >> 16) % 146) - 73);
        rng = rng * 1664525u + 1013904223u;
        float gz = (float)((int)((rng >> 16) % 146) - 73);
        float sway = sinf(time_sec * 2.2f + (float)i) * 0.55f;
        v[k++] = (GuVert){g1, gx - 1.8f, 0.65f, gz};
        v[k++] = (GuVert){g1, gx + 1.8f, 0.65f, gz};
        v[k++] = (GuVert){g1, gx + sway, 4.65f, gz};
        v[k++] = (GuVert){g2, gx, 0.65f, gz - 1.8f};
        v[k++] = (GuVert){g2, gx, 0.65f, gz + 1.8f};
        v[k++] = (GuVert){g2, gx + sway * 0.7f, 4.35f, gz};
    }
    bind_texture(-1);
    sceGumDrawArray(GU_TRIANGLES, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, k, 0, v);
}

void gfx_draw_island(const Island *isl, float cam_x, float cam_z) {
    float dx = isl->x - cam_x;
    float dz = isl->y - cam_z;
    if (dx * dx + dz * dz > 750.0f * 750.0f) return;

    uint32_t sand = COL_RGB(228, 202, 142);
    uint32_t land = COL_RGB(98, 162, 70);
    uint32_t peak = COL_RGB(68, 118, 48);
    if (isl->region == REGION_SE) {
        sand = COL_RGB(98, 88, 92);
        land = COL_RGB(70, 58, 64);
        peak = COL_RGB(224, 84, 34);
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
        draw_quad_3d(b1, b2, m2, m1, (i & 1) ? shade_col(sand, 0.88f) : sand);

        if (isl->geo == GEO_RING_ATOLL || isl->geo == GEO_CALDERA_RING) {
            Vec3f in1 = {isl->x + cosf(a1) * r * 0.35f, 1.0f, isl->y + sinf(a1) * r * 0.35f};
            Vec3f in2 = {isl->x + cosf(a2) * r * 0.35f, 1.0f, isl->y + sinf(a2) * r * 0.35f};
            draw_quad_3d(m1, m2, in2, in1, land);
        } else {
            Vec3f top = {isl->x, h, isl->y};
            draw_tri_3d(m1, m2, top, (isl->geo == GEO_VOLCANIC_PEAK) ? peak : ((i & 1) ? shade_col(land, 0.85f) : land));
        }
    }

    if (isl->has_village) {
        gfx_draw_house(isl->x + r * 0.28f, h * 0.45f, isl->y - r * 0.22f, 0.4f, COL_RGB(224, 210, 185), COL_RGB(178, 56, 44));
        gfx_draw_house(isl->x - r * 0.26f, h * 0.45f, isl->y + r * 0.20f, 1.9f, COL_RGB(214, 200, 178), COL_RGB(162, 72, 42));
    }
    if (isl->base_settled) {
        gfx_draw_cel_box(isl->x, h + 10.0f, isl->y, 8.0f, 20.0f, 8.0f, 0.0f, COL_RGB(128, 86, 48), TEX_WOOD, true);
        gfx_draw_cel_box(isl->x + 5.0f, h + 22.0f, isl->y, 10.0f, 6.0f, 1.5f, 0.0f, COL_RGB(16, 195, 135), TEX_FABRIC, true);
    }
}

/* Humanoid Cel-Shaded 3D Character with Boots, Belt, Textured Coat, Face, Hat & Active Tool */
void gfx_draw_humanoid(float wx, float wy, float wz, float yaw, float walk_phase,
                       uint32_t skin, uint32_t coat, uint32_t hat,
                       int sword_tier, int gun_tier, int outfit_tier,
                       float swing_anim, bool is_ranged, NpcRole role, int held_tool) {
    bool is_merchant = (role == NPC_ROLE_MERCHANT);
    bool is_friendly = (role != NPC_ROLE_ENEMY);
    Vec3f base = {wx, wy, wz};
    float leg_swing = sinf(walk_phase) * 2.2f;
    float arm_swing = -leg_swing;
    uint32_t pants = COL_RGB(52, 46, 42);
    uint32_t boots = COL_RGB(34, 24, 18);

    /* Boots + Legs */
    Vec3f lb = vadd(base, rot_y((Vec3f){ leg_swing * 1.1f, 0.8f, -1.3f}, yaw));
    Vec3f rb = vadd(base, rot_y((Vec3f){-leg_swing * 1.1f, 0.8f,  1.3f}, yaw));
    gfx_draw_cel_box(lb.x, lb.y, lb.z, 2.2f, 1.6f, 1.7f, yaw, boots, -1, false);
    gfx_draw_cel_box(rb.x, rb.y, rb.z, 2.2f, 1.6f, 1.7f, yaw, boots, -1, false);

    Vec3f ll = vadd(base, rot_y((Vec3f){ leg_swing * 0.7f, 3.0f, -1.3f}, yaw));
    Vec3f rl = vadd(base, rot_y((Vec3f){-leg_swing * 0.7f, 3.0f,  1.3f}, yaw));
    gfx_draw_cel_box(ll.x, ll.y, ll.z, 1.6f, 3.2f, 1.6f, yaw, pants, TEX_FABRIC, false);
    gfx_draw_cel_box(rl.x, rl.y, rl.z, 1.6f, 3.2f, 1.6f, yaw, pants, TEX_FABRIC, false);

    /* Waist Belt + Gold Buckle */
    gfx_draw_cel_box(wx, wy + 5.0f, wz, 3.2f, 1.1f, 4.4f, yaw, COL_RGB(42, 28, 18), -1, true);
    Vec3f bkl = vadd(base, rot_y((Vec3f){1.7f, 5.0f, 0.0f}, yaw));
    gfx_draw_cel_box(bkl.x, bkl.y, bkl.z, 0.5f, 1.0f, 1.2f, yaw, COL_RGB(245, 205, 65), -1, false);

    /* Humanoid Tapered Torso (Textured Fabric Coat) */
    uint32_t final_coat = coat;
    if (role == NPC_ROLE_MERCHANT) final_coat = COL_RGB(220, 170, 38);
    else if (role == NPC_ROLE_OLD_CAPTAIN) final_coat = COL_RGB(145, 125, 102);
    else if (role == NPC_ROLE_GENERAL) final_coat = COL_RGB(28, 56, 148);
    else if (role == NPC_ROLE_CREW_BASE) final_coat = COL_RGB(46, 138, 82);
    gfx_draw_cel_box(wx, wy + 7.6f, wz, 3.4f, 4.4f, 4.8f, yaw, final_coat, TEX_FABRIC, true);

    if (outfit_tier >= 1 || is_merchant) {
        uint32_t trim = (outfit_tier >= 2 || is_merchant) ? COL_RGB(248, 210, 68) : COL_RGB(195, 165, 88);
        gfx_draw_cel_box(wx, wy + 9.8f, wz, 3.8f, 1.1f, 6.2f, yaw, trim, -1, true);
    }

    /* Left Arm + Hand */
    Vec3f la = vadd(base, rot_y((Vec3f){arm_swing * 0.7f, 7.6f, -3.2f}, yaw));
    gfx_draw_cel_box(la.x, la.y, la.z, 1.4f, 3.8f, 1.4f, yaw, final_coat, TEX_FABRIC, false);
    gfx_draw_cel_box(la.x, la.y - 2.2f, la.z, 1.2f, 1.1f, 1.2f, yaw, skin, -1, false);

    /* Right Arm + Hand + Active Tool / Weapon */
    float sw_fwd = (swing_anim > 0.0f) ? (3.5f * sinf(swing_anim * 14.0f)) : (arm_swing * 0.7f);
    Vec3f ra = vadd(base, rot_y((Vec3f){sw_fwd, 7.6f, 3.2f}, yaw));
    gfx_draw_cel_box(ra.x, ra.y, ra.z, 1.4f, 3.8f, 1.4f, yaw, final_coat, TEX_FABRIC, false);
    gfx_draw_cel_box(ra.x, ra.y - 2.2f, ra.z, 1.2f, 1.1f, 1.2f, yaw, skin, -1, false);

    if (!is_friendly) {
        if (is_ranged || held_tool == TOOL_GUN) {
            float gun_len = 4.2f + gun_tier * 1.2f;
            uint32_t gcol = (gun_tier >= 2) ? COL_RGB(210, 175, 65) : COL_RGB(68, 72, 82);
            Vec3f gp = vadd(ra, rot_y((Vec3f){gun_len * 0.5f, -1.6f, 0.0f}, yaw));
            gfx_draw_cel_box(gp.x, gp.y, gp.z, gun_len, 1.1f, 1.0f, yaw, gcol, -1, true);
        } else if (held_tool == TOOL_SHOVEL) {
            Vec3f sh = vadd(ra, rot_y((Vec3f){3.5f, -1.2f, 0.0f}, yaw));
            gfx_draw_cel_box(sh.x, sh.y, sh.z, 6.5f, 0.7f, 0.7f, yaw, COL_RGB(125, 82, 42), TEX_WOOD, true);
            Vec3f sp = vadd(ra, rot_y((Vec3f){7.2f, -1.2f, 0.0f}, yaw));
            gfx_draw_cel_box(sp.x, sp.y, sp.z, 2.2f, 0.5f, 2.2f, yaw, COL_RGB(185, 192, 200), -1, true);
        } else if (held_tool == TOOL_HAMMER) {
            Vec3f hm = vadd(ra, rot_y((Vec3f){3.0f, -1.0f, 0.0f}, yaw));
            gfx_draw_cel_box(hm.x, hm.y, hm.z, 4.5f, 0.8f, 0.8f, yaw, COL_RGB(125, 82, 42), TEX_WOOD, true);
            Vec3f hd = vadd(ra, rot_y((Vec3f){5.2f, -1.0f, 0.0f}, yaw));
            gfx_draw_cel_box(hd.x, hd.y, hd.z, 1.8f, 2.6f, 1.8f, yaw, COL_RGB(165, 172, 182), -1, true);
        } else {
            /* Sword */
            float blade_len = 6.8f + sword_tier * 2.2f;
            uint32_t blade_col = (sword_tier == 0) ? COL_RGB(185, 180, 175)
                               : ((sword_tier == 1) ? COL_RGB(235, 245, 255) : COL_RGB(95, 248, 255));
            uint32_t hilt_col  = (sword_tier >= 1) ? COL_RGB(245, 200, 55) : COL_RGB(95, 62, 34);
            float sw_yaw = yaw + ((swing_anim > 0.0f) ? (1.1f - swing_anim * 8.0f) : 0.0f);
            Vec3f hilt  = vadd(ra, rot_y((Vec3f){1.6f, -1.4f, 0.0f}, sw_yaw));
            Vec3f blade = vadd(ra, rot_y((Vec3f){2.0f + blade_len * 0.5f, -1.2f, 0.0f}, sw_yaw));
            gfx_draw_cel_box(hilt.x, hilt.y, hilt.z, 1.2f, 2.2f, 1.2f, sw_yaw, hilt_col, -1, true);
            gfx_draw_cel_box(blade.x, blade.y, blade.z, blade_len, 0.8f, 0.5f, sw_yaw, blade_col, -1, true);
        }
    }

    /* Neck, Head, Eyes & Tricorne Hat */
    gfx_draw_cel_box(wx, wy + 10.3f, wz, 1.6f, 1.0f, 1.6f, yaw, skin, -1, false);
    gfx_draw_cel_box(wx, wy + 12.2f, wz, 3.2f, 3.2f, 3.2f, yaw, skin, -1, true);
    /* Eyes facing forward (+X) */
    Vec3f el = vadd(base, rot_y((Vec3f){1.7f, 12.6f, -0.7f}, yaw));
    Vec3f er = vadd(base, rot_y((Vec3f){1.7f, 12.6f,  0.7f}, yaw));
    gfx_draw_cel_box(el.x, el.y, el.z, 0.3f, 0.6f, 0.5f, yaw, COL_RGB(20, 20, 25), -1, false);
    gfx_draw_cel_box(er.x, er.y, er.z, 0.3f, 0.6f, 0.5f, yaw, COL_RGB(20, 20, 25), -1, false);

    /* Pirate Hat Brim + Crown */
    uint32_t fhat = is_merchant ? COL_RGB(165, 42, 42) : hat;
    gfx_draw_cel_box(wx, wy + 14.1f, wz, 5.8f, 0.9f, 5.8f, yaw, fhat, TEX_FABRIC, true);
    gfx_draw_cel_box(wx, wy + 15.2f, wz, 3.4f, 1.6f, 3.4f, yaw, fhat, TEX_FABRIC, true);
    if (outfit_tier >= 2 || is_merchant) {
        gfx_draw_cel_box(wx, wy + 16.5f, wz, 1.4f, 2.0f, 1.4f, yaw, COL_RGB(250, 215, 68), -1, true);
    }
}

/* ================= 2000s PSP/PS2 GLOSSY 2D UI ================= */

void gfx_begin_2d(void) {
    sceGuDisable(GU_DEPTH_TEST);
    sceGuDisable(GU_TEXTURE_2D); g_bound_tex = -1;
    sceGuEnable(GU_BLEND);
    sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
}

void gfx_rect_2d(int x, int y, int w, int h, uint32_t col) {
    if (w <= 0 || h <= 0) return;
    GuVert *v = (GuVert *)sceGuGetMemory(2 * sizeof(GuVert));
    v[0] = (GuVert){col, (float)x,       (float)y,       0.0f};
    v[1] = (GuVert){col, (float)(x + w), (float)(y + h), 0.0f};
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

/* Classic 2000s PSP/PS2 Glossy Glass Panel with Specular Top Highlight & Gold Corner Studs */
void gfx_glossy_panel_2d(int x, int y, int w, int h, uint32_t top_col, uint32_t bot_col, uint32_t border_col) {
    gfx_rect_2d(x + 3, y + 3, w, h, COL_RGBA(0, 0, 0, 120));
    gfx_grad_rect_2d(x, y, w, h, top_col, bot_col);
    /* Glossy 2000s top glass sheen */
    gfx_grad_rect_2d(x + 2, y + 2, w - 4, h / 3, COL_RGBA(255, 255, 255, 48), COL_RGBA(255, 255, 255, 4));
    /* Beveled gold frame */
    gfx_rect_2d(x, y, w, 2, border_col);
    gfx_rect_2d(x, y + h - 2, w, 2, shade_col(border_col, 0.55f));
    gfx_rect_2d(x, y, 2, h, border_col);
    gfx_rect_2d(x + w - 2, y, 2, h, shade_col(border_col, 0.55f));
    /* Corner rivets */
    uint32_t stud = COL_RGB(255, 238, 155);
    gfx_rect_2d(x + 1, y + 1, 3, 3, stud);
    gfx_rect_2d(x + w - 4, y + 1, 3, 3, stud);
    gfx_rect_2d(x + 1, y + h - 4, 3, 3, stud);
    gfx_rect_2d(x + w - 4, y + h - 4, 3, 3, stud);
}

void gfx_line_2d(int x1, int y1, int x2, int y2, uint32_t col) {
    GuVert *v = (GuVert *)sceGuGetMemory(2 * sizeof(GuVert));
    v[0] = (GuVert){col, (float)x1, (float)y1, 0.0f};
    v[1] = (GuVert){col, (float)x2, (float)y2, 0.0f};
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
    gfx_text_2d(x + 1, y + 1, str, scale, COL_RGBA(0, 0, 0, 200));
    gfx_text_2d(x, y, str, scale, col);
}

void gfx_health_bar_2d(int x, int y, int w, int h, int hp, int max_hp) {
    if (max_hp <= 0) return;
    if (hp < 0) hp = 0;
    if (hp > max_hp) hp = max_hp;
    gfx_rect_2d(x - 1, y - 1, w + 2, h + 2, COL_RGB(230, 195, 92));
    gfx_grad_rect_2d(x, y, w, h, COL_RGB(55, 14, 18), COL_RGB(30, 8, 10));
    int fill_w = (w * hp) / max_hp;
    uint32_t c1 = (hp * 3 > max_hp * 2) ? COL_RGB(78, 240, 145)
                : ((hp * 3 > max_hp) ? COL_RGB(255, 224, 65) : COL_RGB(248, 92, 78));
    gfx_grad_rect_2d(x, y, fill_w, h, c1, shade_col(c1, 0.58f));
    gfx_rect_2d(x, y, fill_w, 2, COL_RGBA(255, 255, 255, 110));
}

void gfx_draw_tool_hotbar_2d(int active_tool) {
    static const char *names[TOOL_COUNT] = { "ESPADA", "PISTOLA", "PA", "BASE" };
    int bx = 252, by = SCREEN_H - 36;
    for (int i = 0; i < TOOL_COUNT; i++) {
        bool sel = (i == active_tool);
        int sx = bx + i * 56;
        gfx_glossy_panel_2d(sx, by, 52, 22,
                            sel ? COL_RGBA(185, 132, 32, 235) : COL_RGBA(20, 38, 62, 210),
                            sel ? COL_RGBA(120, 78, 16, 240)  : COL_RGBA(10, 20, 36, 220),
                            sel ? COL_RGB(255, 235, 110) : COL_RGB(120, 145, 175));
        gfx_text_shadow_2d(sx + 5, by + 7, names[i], 1, sel ? COL_RGB(255, 250, 210) : COL_RGB(190, 205, 220));
    }
}
