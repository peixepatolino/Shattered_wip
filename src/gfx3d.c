#include "gfx3d.h"
#include <pspgu.h>
#include <pspgum.h>
#include <pspdisplay.h>
#include <pspge.h>
#include <math.h>
#include <string.h>
#include <ctype.h>

#define BUF_WIDTH 512
#define SCR_WIDTH 480
#define SCR_HEIGHT 272

typedef struct {
    uint32_t color;
    float x, y, z;
} GuVert;

static unsigned int __attribute__((aligned(16))) g_list[262144];
static void *g_fbp0 = (void *)0;
static void *g_fbp1 = (void *)(BUF_WIDTH * SCR_HEIGHT * 4);
static void *g_zbp  = (void *)(BUF_WIDTH * SCR_HEIGHT * 8);

/* Cached camera basis for projecting 3D floating health bars to 2D */
static Vec3f g_cam_eye, g_cam_fwd, g_cam_right, g_cam_up;

/* 5x7 Bitmap Font (ASCII 32..95) */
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
    if (r > 255) r = 255; if (g > 255) g = 255; if (b > 255) b = 255;
    return COL_RGBA(r, g, b, a);
}

void gfx_init(void) {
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
    sceGumPerspective(60.0f, (float)SCR_WIDTH / (float)SCR_HEIGHT, 1.0f, 900.0f);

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

    /* Cache basis for 3D->2D floating health bar projection */
    g_cam_eye = (Vec3f){ex, ey, ez};
    float fx = cx - ex, fy = cy - ey, fz = cz - ez;
    float fl = sqrtf(fx*fx + fy*fy + fz*fz);
    if (fl < 0.001f) fl = 1.0f;
    g_cam_fwd = (Vec3f){fx/fl, fy/fl, fz/fl};
    /* right = cross(fwd, up) */
    float rx = -g_cam_fwd.z, ry = 0.0f, rz = g_cam_fwd.x;
    float rl = sqrtf(rx*rx + rz*rz);
    if (rl < 0.001f) rl = 1.0f;
    g_cam_right = (Vec3f){rx/rl, ry, rz/rl};
    /* up = cross(right, fwd) */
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

void gfx_draw_ground_plane(float cx, float cz, float half_size, float y, uint32_t col) {
    draw_quad_3d(
        (Vec3f){cx - half_size, y, cz - half_size},
        (Vec3f){cx + half_size, y, cz - half_size},
        (Vec3f){cx + half_size, y, cz + half_size},
        (Vec3f){cx - half_size, y, cz + half_size},
        col
    );
}

void gfx_draw_ocean(float center_x, float center_z, RegionId reg) {
    uint32_t sea[4] = {
        COL_RGB(24, 134, 152), COL_RGB(22, 86, 146), COL_RGB(24, 106, 104), COL_RGB(48, 52, 78)
    };
    uint32_t wave[4] = {
        COL_RGB(48, 168, 186), COL_RGB(46, 118, 178), COL_RGB(46, 138, 136), COL_RGB(72, 76, 108)
    };
    gfx_draw_ground_plane(center_x, center_z, 800.0f, 0.0f, sea[reg]);

    /* 3D Ocean Wave Grid Lines */
    float gx0 = floorf(center_x / 40.0f) * 40.0f;
    float gz0 = floorf(center_z / 40.0f) * 40.0f;
    GuVert *v = (GuVert *)sceGuGetMemory(18 * 4 * sizeof(GuVert));
    int idx = 0;
    for (int i = -4; i <= 4; i++) {
        float off = i * 40.0f;
        v[idx++] = (GuVert){wave[reg], gx0 - 220.0f, 0.15f, gz0 + off};
        v[idx++] = (GuVert){wave[reg], gx0 + 220.0f, 0.15f, gz0 + off};
        v[idx++] = (GuVert){wave[reg], gx0 + off,    0.15f, gz0 - 220.0f};
        v[idx++] = (GuVert){wave[reg], gx0 + off,    0.15f, gz0 + 220.0f};
    }
    sceGumDrawArray(GU_LINES, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, idx, 0, v);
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

    draw_quad_3d(p[4], p[5], p[6], p[7], c_top); /* Top */
    draw_quad_3d(p[0], p[1], p[5], p[4], c_s1);  /* Front */
    draw_quad_3d(p[1], p[2], p[6], p[5], c_s2);  /* Right */
    draw_quad_3d(p[2], p[3], p[7], p[6], c_s1);  /* Back */
    draw_quad_3d(p[3], p[0], p[4], p[7], c_s2);  /* Left */
}

void gfx_draw_ship(float wx, float wz, float yaw, float scale, uint32_t hull_col, uint32_t sail_col, int ship_class) {
    float len = (18.0f + ship_class * 5.0f) * scale;
    float wid = (8.0f + ship_class * 2.0f) * scale;
    float hgt = (4.5f + ship_class * 1.0f) * scale;
    Vec3f base = {wx, 0.0f, wz};

    /* 3D Hull + Deck + Pointed Bow */
    gfx_draw_box(wx, hgt * 0.5f, wz, len * 0.8f, hgt, wid, yaw, hull_col);
    Vec3f bow_tip = vadd(base, rot_y((Vec3f){len * 0.72f, hgt * 0.9f, 0.0f}, yaw));
    Vec3f bow_l   = vadd(base, rot_y((Vec3f){len * 0.40f, hgt, -wid * 0.5f}, yaw));
    Vec3f bow_r   = vadd(base, rot_y((Vec3f){len * 0.40f, hgt,  wid * 0.5f}, yaw));
    Vec3f bow_b   = vadd(base, rot_y((Vec3f){len * 0.40f, 0.2f, 0.0f}, yaw));
    draw_tri_3d(bow_tip, bow_l, bow_r, shade_col(hull_col, 1.1f));
    draw_tri_3d(bow_tip, bow_l, bow_b, shade_col(hull_col, 0.8f));
    draw_tri_3d(bow_tip, bow_r, bow_b, shade_col(hull_col, 0.7f));

    /* Masts & Billowing 3D Sails */
    int masts = ship_class + 1;
    uint32_t mast_col = COL_RGB(88, 56, 32);
    for (int m = 0; m < masts; m++) {
        float ox = (m == 0) ? 0.0f : ((m == 1) ? -len * 0.28f : len * 0.28f);
        Vec3f mp = vadd(base, rot_y((Vec3f){ox, hgt + 9.0f * scale, 0.0f}, yaw));
        gfx_draw_box(mp.x, mp.y, mp.z, 1.4f * scale, 18.0f * scale, 1.4f * scale, yaw, mast_col);

        float sw = wid * 0.85f;
        Vec3f s1 = vadd(base, rot_y((Vec3f){ox + 1.4f * scale, hgt + 16.0f * scale, -sw}, yaw));
        Vec3f s2 = vadd(base, rot_y((Vec3f){ox + 1.4f * scale, hgt + 16.0f * scale,  sw}, yaw));
        Vec3f s3 = vadd(base, rot_y((Vec3f){ox + 3.2f * scale, hgt + 5.0f * scale,   sw}, yaw));
        Vec3f s4 = vadd(base, rot_y((Vec3f){ox + 3.2f * scale, hgt + 5.0f * scale,  -sw}, yaw));
        draw_quad_3d(s1, s2, s3, s4, sail_col);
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
        Vec3f b1 = {isl->x + cosf(a1) * r, 0.3f, isl->y + sinf(a1) * r};
        Vec3f b2 = {isl->x + cosf(a2) * r, 0.3f, isl->y + sinf(a2) * r};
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

void gfx_draw_pirate(float wx, float wy, float wz, float yaw, uint32_t skin, uint32_t coat, uint32_t hat, bool swinging) {
    gfx_draw_box(wx, wy + 3.5f, wz, 4.5f, 7.0f, 5.5f, yaw, coat);
    gfx_draw_box(wx, wy + 9.0f, wz, 4.0f, 4.0f, 4.0f, yaw, skin);
    gfx_draw_box(wx, wy + 11.8f, wz, 6.5f, 2.0f, 6.5f, yaw, hat);
    if (swinging) {
        Vec3f sw = vadd((Vec3f){wx, wy + 5.5f, wz}, rot_y((Vec3f){9.0f, 0.0f, 2.0f}, yaw));
        gfx_draw_box(sw.x, sw.y, sw.z, 11.0f, 1.2f, 1.2f, yaw, COL_RGB(240, 245, 255));
    }
}

/* ================= 2D HARDWARE UI ================= */

void gfx_begin_2d(void) {
    sceGuDisable(GU_DEPTH_TEST);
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

void gfx_health_bar_2d(int x, int y, int w, int h, int hp, int max_hp) {
    if (max_hp <= 0) return;
    if (hp < 0) hp = 0;
    if (hp > max_hp) hp = max_hp;
    gfx_rect_2d(x - 1, y - 1, w + 2, h + 2, COL_RGB(15, 15, 20));
    gfx_rect_2d(x, y, w, h, COL_RGB(100, 24, 24));
    int fill_w = (w * hp) / max_hp;
    uint32_t col = (hp * 3 > max_hp * 2) ? COL_RGB(46, 204, 113)
                 : ((hp * 3 > max_hp) ? COL_RGB(241, 196, 15) : COL_RGB(231, 76, 60));
    gfx_rect_2d(x, y, fill_w, h, col);
}
