#include "models.h"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>

typedef struct {
    SDL_Vertex v[3];
    float depth;
} RenderTri;

static MeshModel g_ship_mesh;
static RenderTri g_tris[MAX_RENDER_TRIS];
static int g_tri_count = 0;
static Camera3D g_cam;

static bool load_obj_file(const char *path, MeshModel *m) {
    FILE *f = fopen(path, "r");
    if (!f) return false;
    m->vert_count = 0;
    m->face_count = 0;
    char line[128];
    while (fgets(line, sizeof(line), f)) {
        if (line[0] == 'v' && line[1] == ' ' && m->vert_count < MAX_OBJ_VERTS) {
            Vec3 v = {0, 0, 0};
            if (sscanf(line + 2, "%f %f %f", &v.x, &v.y, &v.z) == 3) {
                m->verts[m->vert_count++] = v;
            }
        } else if (line[0] == 'f' && line[1] == ' ' && m->face_count < MAX_OBJ_FACES) {
            int a = 0, b = 0, c = 0;
            if (sscanf(line + 2, "%d/%*[^ ] %d/%*[^ ] %d", &a, &b, &c) == 3 ||
                sscanf(line + 2, "%d %d %d", &a, &b, &c) == 3) {
                if (a > 0 && b > 0 && c > 0 &&
                    a <= m->vert_count && b <= m->vert_count && c <= m->vert_count) {
                    m->faces[m->face_count][0] = a - 1;
                    m->faces[m->face_count][1] = b - 1;
                    m->faces[m->face_count][2] = c - 1;
                    m->face_count++;
                }
            }
        }
    }
    fclose(f);
    m->loaded_from_file = (m->face_count > 0);
    return m->loaded_from_file;
}

void models_init(void) {
    memset(&g_ship_mesh, 0, sizeof(g_ship_mesh));
    load_obj_file("assets/models/ship.obj", &g_ship_mesh);
}

void r3d_begin_frame(const Camera3D *cam) {
    g_cam = *cam;
    g_tri_count = 0;
}

/* World coords: X = East, Y = South, Z = Up (altitude) */
bool r3d_project_point(const Camera3D *cam, Vec3 p, float *out_x, float *out_y, float *out_z) {
    float dx = p.x - cam->x;
    float dy = p.y - cam->y;
    float dz = p.z - cam->z;

    float cy = cosf(cam->yaw);
    float sy = sinf(cam->yaw);

    /* Forward along yaw = (cy, sy), Right = (-sy, cy) */
    float fwd   = dx * cy + dy * sy;
    float right = -dx * sy + dy * cy;
    float up    = dz;

    float cp = cosf(cam->pitch);
    float sp = sinf(cam->pitch);
    float cz = fwd * cp - up * sp;
    float cy_cam = fwd * sp + up * cp;

    if (cz < 3.0f) return false;

    float scale = cam->fov / cz;
    *out_x = SCREEN_W * 0.5f + right * scale;
    *out_y = SCREEN_H * 0.5f - cy_cam * scale;
    *out_z = cz;
    return true;
}

void r3d_push_tri(Vec3 a, Vec3 b, Vec3 c, SDL_Color col) {
    if (g_tri_count >= MAX_RENDER_TRIS) return;
    float x1, y1, z1, x2, y2, z2, x3, y3, z3;
    if (!r3d_project_point(&g_cam, a, &x1, &y1, &z1)) return;
    if (!r3d_project_point(&g_cam, b, &x2, &y2, &z2)) return;
    if (!r3d_project_point(&g_cam, c, &x3, &y3, &z3)) return;

    if ((x1 < -120 && x2 < -120 && x3 < -120) || (x1 > SCREEN_W + 120 && x2 > SCREEN_W + 120 && x3 > SCREEN_W + 120)) return;
    if ((y1 < -120 && y2 < -120 && y3 < -120) || (y1 > SCREEN_H + 120 && y2 > SCREEN_H + 120 && y3 > SCREEN_H + 120)) return;

    float avg_z = (z1 + z2 + z3) * 0.3333f;
    if (avg_z > 650.0f) return;

    /* Subtle distance fog darkening for 3D depth */
    float fog = 1.0f - (avg_z / 750.0f);
    if (fog < 0.35f) fog = 0.35f;
    SDL_Color shaded = {
        (Uint8)(col.r * fog),
        (Uint8)(col.g * fog),
        (Uint8)(col.b * fog),
        col.a
    };

    RenderTri *rt = &g_tris[g_tri_count++];
    rt->depth = avg_z;
    rt->v[0].position.x = x1; rt->v[0].position.y = y1; rt->v[0].color = shaded; rt->v[0].tex_coord.x = 0; rt->v[0].tex_coord.y = 0;
    rt->v[1].position.x = x2; rt->v[1].position.y = y2; rt->v[1].color = shaded; rt->v[1].tex_coord.x = 0; rt->v[1].tex_coord.y = 0;
    rt->v[2].position.x = x3; rt->v[2].position.y = y3; rt->v[2].color = shaded; rt->v[2].tex_coord.x = 0; rt->v[2].tex_coord.y = 0;
}

void r3d_push_quad(Vec3 a, Vec3 b, Vec3 c, Vec3 d, SDL_Color col) {
    r3d_push_tri(a, b, c, col);
    r3d_push_tri(a, c, d, col);
}

static int cmp_tri_desc(const void *p1, const void *p2) {
    const RenderTri *a = (const RenderTri *)p1;
    const RenderTri *b = (const RenderTri *)p2;
    if (a->depth < b->depth) return 1;
    if (a->depth > b->depth) return -1;
    return 0;
}

void r3d_flush(SDL_Renderer *ren) {
    if (g_tri_count <= 0) return;
    qsort(g_tris, (size_t)g_tri_count, sizeof(RenderTri), cmp_tri_desc);
    for (int i = 0; i < g_tri_count; i++) {
        SDL_RenderGeometry(ren, NULL, g_tris[i].v, 3, NULL, 0);
    }
}

static Vec3 rot_z(Vec3 p, float yaw) {
    float c = cosf(yaw), s = sinf(yaw);
    Vec3 r = { p.x * c - p.y * s, p.x * s + p.y * c, p.z };
    return r;
}

static Vec3 v_add(Vec3 a, Vec3 b) {
    Vec3 r = { a.x + b.x, a.y + b.y, a.z + b.z };
    return r;
}

void r3d_push_box(Vec3 center, float sx, float sy, float sz, float yaw, SDL_Color col) {
    float hx = sx * 0.5f, hy = sy * 0.5f, hz = sz * 0.5f;
    Vec3 c[8] = {
        {-hx, -hy, -hz}, { hx, -hy, -hz}, { hx,  hy, -hz}, {-hx,  hy, -hz},
        {-hx, -hy,  hz}, { hx, -hy,  hz}, { hx,  hy,  hz}, {-hx,  hy,  hz}
    };
    for (int i = 0; i < 8; i++) c[i] = v_add(center, rot_z(c[i], yaw));

    SDL_Color top_c  = { (Uint8)(col.r < 235 ? col.r + 20 : 255), (Uint8)(col.g < 235 ? col.g + 20 : 255), (Uint8)(col.b < 235 ? col.b + 20 : 255), 255 };
    SDL_Color side_c = { (Uint8)(col.r * 0.82f), (Uint8)(col.g * 0.82f), (Uint8)(col.b * 0.82f), 255 };

    r3d_push_quad(c[4], c[5], c[6], c[7], top_c);  /* Top */
    r3d_push_quad(c[0], c[1], c[5], c[4], side_c); /* Side 1 */
    r3d_push_quad(c[1], c[2], c[6], c[5], col);    /* Side 2 */
    r3d_push_quad(c[2], c[3], c[7], c[6], side_c); /* Side 3 */
    r3d_push_quad(c[3], c[0], c[4], c[7], col);    /* Side 4 */
}

void r3d_draw_ocean_and_sky(SDL_Renderer *ren, const Camera3D *cam, RegionId reg) {
    /* Horizon line from camera pitch */
    int horizon = (int)(SCREEN_H * 0.5f - tanf(cam->pitch) * cam->fov);
    if (horizon < 30) horizon = 30;
    if (horizon > SCREEN_H - 40) horizon = SCREEN_H - 40;

    SDL_Color sky_top[4] = {
        {70, 165, 225, 255}, {55, 115, 195, 255}, {75, 145, 155, 255}, {65, 42, 58, 255}
    };
    SDL_Color sky_bot[4] = {
        {175, 225, 245, 255}, {150, 195, 235, 255}, {155, 205, 200, 255}, {145, 78, 62, 255}
    };
    SDL_Color sea_col[4] = {
        {24, 128, 145, 255}, {22, 82, 138, 255}, {22, 98, 96, 255}, {44, 48, 72, 255}
    };

    /* Sky */
    SDL_Rect r_top = {0, 0, SCREEN_W, horizon / 2};
    SDL_SetRenderDrawColor(ren, sky_top[reg].r, sky_top[reg].g, sky_top[reg].b, 255);
    SDL_RenderFillRect(ren, &r_top);

    SDL_Rect r_bot = {0, horizon / 2, SCREEN_W, horizon - horizon / 2};
    SDL_SetRenderDrawColor(ren, sky_bot[reg].r, sky_bot[reg].g, sky_bot[reg].b, 255);
    SDL_RenderFillRect(ren, &r_bot);

    /* Ocean */
    SDL_Rect r_sea = {0, horizon, SCREEN_W, SCREEN_H - horizon};
    SDL_SetRenderDrawColor(ren, sea_col[reg].r, sea_col[reg].g, sea_col[reg].b, 255);
    SDL_RenderFillRect(ren, &r_sea);

    /* 3D Ocean Wave Lines */
    SDL_SetRenderDrawColor(ren, sea_col[reg].r + 22, sea_col[reg].g + 25, sea_col[reg].b + 25, 255);
    float gx0 = floorf(cam->x / 40.0f) * 40.0f;
    float gy0 = floorf(cam->y / 40.0f) * 40.0f;
    for (int ix = -4; ix <= 4; ix++) {
        for (int iy = -4; iy <= 4; iy++) {
            float wx = gx0 + ix * 40.0f;
            float wy = gy0 + iy * 40.0f;
            float sx1, sy1, sz1, sx2, sy2, sz2;
            Vec3 p1 = {wx, wy, 0.0f};
            Vec3 p2 = {wx + 12.0f, wy, 0.0f};
            if (r3d_project_point(cam, p1, &sx1, &sy1, &sz1) &&
                r3d_project_point(cam, p2, &sx2, &sy2, &sz2)) {
                if (sy1 >= horizon && sy1 < SCREEN_H) {
                    SDL_RenderDrawLine(ren, (int)sx1, (int)sy1, (int)sx2, (int)sy2);
                }
            }
        }
    }
}

void r3d_add_ship(float wx, float wy, float wz, float yaw, float scale,
                  SDL_Color hull_col, SDL_Color sail_col, int ship_class) {
    Vec3 base = {wx, wy, wz};
    if (g_ship_mesh.loaded_from_file) {
        for (int i = 0; i < g_ship_mesh.face_count; i++) {
            Vec3 a = g_ship_mesh.verts[g_ship_mesh.faces[i][0]];
            Vec3 b = g_ship_mesh.verts[g_ship_mesh.faces[i][1]];
            Vec3 c = g_ship_mesh.verts[g_ship_mesh.faces[i][2]];
            /* Convert OBJ (Y-up) to our Z-up world */
            Vec3 pa = {a.x * 5.0f * scale, a.z * 5.0f * scale, a.y * 5.0f * scale};
            Vec3 pb = {b.x * 5.0f * scale, b.z * 5.0f * scale, b.y * 5.0f * scale};
            Vec3 pc = {c.x * 5.0f * scale, c.z * 5.0f * scale, c.y * 5.0f * scale};
            r3d_push_tri(v_add(base, rot_z(pa, yaw)),
                         v_add(base, rot_z(pb, yaw)),
                         v_add(base, rot_z(pc, yaw)), hull_col);
        }
        return;
    }

    float len = (18.0f + ship_class * 5.0f) * scale;
    float wid = (8.0f + ship_class * 2.0f) * scale;
    float hgt = (4.5f + ship_class * 1.0f) * scale;

    /* Main 3D Hull Box + Pointed Bow */
    r3d_push_box((Vec3){wx, wy, wz + hgt * 0.5f}, len * 0.8f, wid, hgt, yaw, hull_col);

    Vec3 bow_tip = v_add(base, rot_z((Vec3){len * 0.72f, 0, hgt * 0.85f}, yaw));
    Vec3 bow_l   = v_add(base, rot_z((Vec3){len * 0.40f, -wid * 0.5f, hgt}, yaw));
    Vec3 bow_r   = v_add(base, rot_z((Vec3){len * 0.40f,  wid * 0.5f, hgt}, yaw));
    r3d_push_tri(bow_tip, bow_l, bow_r, hull_col);

    /* Masts & Billowing 3D Sails */
    int masts = ship_class + 1;
    SDL_Color mast_col = {82, 54, 30, 255};
    for (int m = 0; m < masts; m++) {
        float ox = (m == 0) ? 0.0f : ((m == 1) ? -len * 0.28f : len * 0.28f);
        Vec3 mp = v_add(base, rot_z((Vec3){ox, 0, hgt + 9.0f * scale}, yaw));
        r3d_push_box(mp, 1.4f * scale, 1.4f * scale, 18.0f * scale, yaw, mast_col);

        /* Sail Quad */
        float sw = wid * 0.85f;
        Vec3 s1 = v_add(base, rot_z((Vec3){ox + 1.5f * scale, -sw, hgt + 16.0f * scale}, yaw));
        Vec3 s2 = v_add(base, rot_z((Vec3){ox + 1.5f * scale,  sw, hgt + 16.0f * scale}, yaw));
        Vec3 s3 = v_add(base, rot_z((Vec3){ox + 3.2f * scale,  sw, hgt + 5.0f * scale}, yaw));
        Vec3 s4 = v_add(base, rot_z((Vec3){ox + 3.2f * scale, -sw, hgt + 5.0f * scale}, yaw));
        r3d_push_quad(s1, s2, s3, s4, sail_col);
    }
}

void r3d_add_house(float wx, float wy, float wz, float yaw, SDL_Color wall, SDL_Color roof) {
    r3d_push_box((Vec3){wx, wy, wz + 6.0f}, 14.0f, 12.0f, 12.0f, yaw, wall);
    Vec3 peak = {wx, wy, wz + 19.0f};
    Vec3 c[4] = {
        v_add((Vec3){wx, wy, wz + 12.0f}, rot_z((Vec3){-8, -7, 0}, yaw)),
        v_add((Vec3){wx, wy, wz + 12.0f}, rot_z((Vec3){ 8, -7, 0}, yaw)),
        v_add((Vec3){wx, wy, wz + 12.0f}, rot_z((Vec3){ 8,  7, 0}, yaw)),
        v_add((Vec3){wx, wy, wz + 12.0f}, rot_z((Vec3){-8,  7, 0}, yaw))
    };
    r3d_push_tri(c[0], c[1], peak, roof);
    r3d_push_tri(c[1], c[2], peak, roof);
    r3d_push_tri(c[2], c[3], peak, roof);
    r3d_push_tri(c[3], c[0], peak, roof);
}

void r3d_add_palm(float wx, float wy, float wz) {
    r3d_push_box((Vec3){wx, wy, wz + 7.0f}, 2.2f, 2.2f, 14.0f, 0.0f, (SDL_Color){125, 84, 48, 255});
    SDL_Color leaf = {42, 145, 58, 255};
    Vec3 top = {wx, wy, wz + 14.5f};
    for (int i = 0; i < 4; i++) {
        float a = i * 1.57f;
        Vec3 tip = {wx + cosf(a) * 9.0f, wy + sinf(a) * 9.0f, wz + 11.5f};
        Vec3 mid = {wx + cosf(a + 0.35f) * 5.0f, wy + sinf(a + 0.35f) * 5.0f, wz + 15.0f};
        r3d_push_tri(top, mid, tip, leaf);
    }
}

void r3d_add_island(const Island *isl) {
    float dx = isl->x - g_cam.x;
    float dy = isl->y - g_cam.y;
    if (dx * dx + dy * dy > 620.0f * 620.0f) return;

    SDL_Color sand = {224, 198, 138, 255};
    SDL_Color land = {96, 152, 68, 255};
    SDL_Color peak = {68, 114, 48, 255};
    if (isl->region == REGION_SE) {
        sand = (SDL_Color){92, 84, 88, 255};
        land = (SDL_Color){64, 54, 58, 255};
        peak = (SDL_Color){214, 78, 32, 255};
    }

    float r = isl->radius;
    float h = isl->is_major ? 26.0f : 12.0f;
    int segs = 8;
    float step = 6.2831f / (float)segs;

    for (int i = 0; i < segs; i++) {
        float a1 = i * step, a2 = (i + 1) * step;
        Vec3 b1 = {isl->x + cosf(a1) * r, isl->y + sinf(a1) * r, 0.5f};
        Vec3 b2 = {isl->x + cosf(a2) * r, isl->y + sinf(a2) * r, 0.5f};
        Vec3 m1 = {isl->x + cosf(a1) * r * 0.62f, isl->y + sinf(a1) * r * 0.62f, h * 0.55f};
        Vec3 m2 = {isl->x + cosf(a2) * r * 0.62f, isl->y + sinf(a2) * r * 0.62f, h * 0.55f};
        r3d_push_quad(b1, b2, m2, m1, sand);

        if (isl->geo == GEO_RING_ATOLL || isl->geo == GEO_CALDERA_RING) {
            /* Hollow ring rim */
            Vec3 in1 = {isl->x + cosf(a1) * r * 0.35f, isl->y + sinf(a1) * r * 0.35f, 1.5f};
            Vec3 in2 = {isl->x + cosf(a2) * r * 0.35f, isl->y + sinf(a2) * r * 0.35f, 1.5f};
            r3d_push_quad(m1, m2, in2, in1, land);
        } else {
            Vec3 top = {isl->x, isl->y, h};
            r3d_push_tri(m1, m2, top, (isl->geo == GEO_VOLCANIC_PEAK) ? peak : land);
        }
    }

    if (isl->has_village) {
        r3d_add_house(isl->x + r * 0.3f, isl->y - r * 0.2f, h * 0.45f, 0.4f,
                      (SDL_Color){215, 200, 175, 255}, (SDL_Color){160, 52, 42, 255});
    }
    if (isl->base_settled) {
        /* 3D Pirate Base Watchtower + Green Flag */
        r3d_push_box((Vec3){isl->x, isl->y, h + 10.0f}, 8.0f, 8.0f, 20.0f, 0.0f, (SDL_Color){120, 82, 48, 255});
        r3d_push_box((Vec3){isl->x + 5.0f, isl->y, h + 22.0f}, 10.0f, 1.5f, 6.0f, 0.0f, (SDL_Color){16, 185, 129, 255});
    }
}

void r3d_add_pirate(float wx, float wy, float wz, float yaw,
                    SDL_Color skin, SDL_Color coat, SDL_Color hat, bool swinging) {
    r3d_push_box((Vec3){wx, wy, wz + 3.5f}, 4.5f, 5.5f, 7.0f, yaw, coat);
    r3d_push_box((Vec3){wx, wy, wz + 9.0f}, 4.0f, 4.0f, 4.0f, yaw, skin);
    r3d_push_box((Vec3){wx, wy, wz + 11.8f}, 6.5f, 6.5f, 2.0f, yaw, hat);
    if (swinging) {
        Vec3 sw = v_add((Vec3){wx, wy, wz + 5.5f}, rot_z((Vec3){9.0f, 2.0f, 0.0f}, yaw));
        r3d_push_box(sw, 11.0f, 1.2f, 1.2f, yaw, (SDL_Color){235, 240, 255, 255});
    }
}

void r3d_draw_health_bar(SDL_Renderer *ren, int x, int y, int w, int h, int hp, int max_hp) {
    if (max_hp <= 0) return;
    if (hp < 0) hp = 0;
    if (hp > max_hp) hp = max_hp;

    SDL_Rect bg = {x - 1, y - 1, w + 2, h + 2};
    SDL_SetRenderDrawColor(ren, 15, 15, 18, 255);
    SDL_RenderFillRect(ren, &bg);

    SDL_Rect empty = {x, y, w, h};
    SDL_SetRenderDrawColor(ren, 95, 24, 24, 255);
    SDL_RenderFillRect(ren, &empty);

    int fill_w = (w * hp) / max_hp;
    SDL_Rect fill = {x, y, fill_w, h};
    if (hp * 3 > max_hp * 2) SDL_SetRenderDrawColor(ren, 46, 204, 113, 255);
    else if (hp * 3 > max_hp) SDL_SetRenderDrawColor(ren, 241, 196, 15, 255);
    else SDL_SetRenderDrawColor(ren, 231, 76, 60, 255);
    SDL_RenderFillRect(ren, &fill);
}
