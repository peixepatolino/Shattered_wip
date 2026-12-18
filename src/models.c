#include "models.h"
#include <stdio.h>
#include <math.h>
#include <string.h>

static MeshModel g_ship_mesh;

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
                    m->faces[m->face_count].a = a - 1;
                    m->faces[m->face_count].b = b - 1;
                    m->faces[m->face_count].c = c - 1;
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
    /* Automatically loads Kenney.nl / OpenGameArt pirate ship .obj if present */
    load_obj_file("assets/models/ship.obj", &g_ship_mesh);
}

static void fill_tri(SDL_Renderer *ren, float x1, float y1, float x2, float y2,
                     float x3, float y3, SDL_Color col) {
    SDL_Vertex v[3];
    v[0].position.x = x1; v[0].position.y = y1; v[0].color = col; v[0].tex_coord.x = 0; v[0].tex_coord.y = 0;
    v[1].position.x = x2; v[1].position.y = y2; v[1].color = col; v[1].tex_coord.x = 0; v[1].tex_coord.y = 0;
    v[2].position.x = x3; v[2].position.y = y3; v[2].color = col; v[2].tex_coord.x = 0; v[2].tex_coord.y = 0;
    SDL_RenderGeometry(ren, NULL, v, 3, NULL, 0);
}

static void fill_poly_ring(SDL_Renderer *ren, float cx, float cy, float rx, float ry,
                           int segs, float start_ang, float end_ang, float wobble,
                           uint32_t seed, SDL_Color col) {
    float step = (end_ang - start_ang) / (float)segs;
    for (int i = 0; i < segs; i++) {
        float a1 = start_ang + step * (float)i;
        float a2 = start_ang + step * (float)(i + 1);
        float w1 = 1.0f + wobble * sinf(a1 * 3.0f + (float)(seed & 15)) * cosf(a1 * 2.0f);
        float w2 = 1.0f + wobble * sinf(a2 * 3.0f + (float)(seed & 15)) * cosf(a2 * 2.0f);
        fill_tri(ren, cx, cy,
                 cx + cosf(a1) * rx * w1, cy + sinf(a1) * ry * w1,
                 cx + cosf(a2) * rx * w2, cy + sinf(a2) * ry * w2, col);
    }
}

void models_draw_ship(SDL_Renderer *ren, float sx, float sy, float angle,
                      float scale, SDL_Color hull_col, SDL_Color sail_col, int ship_class) {
    float c = cosf(angle), s = sinf(angle);
    float len = (14.0f + ship_class * 4.0f) * scale;
    float wid = (6.5f + ship_class * 1.8f) * scale;

    if (g_ship_mesh.loaded_from_file) {
        for (int i = 0; i < g_ship_mesh.face_count; i++) {
            Vec3 p[3] = {
                g_ship_mesh.verts[g_ship_mesh.faces[i].a],
                g_ship_mesh.verts[g_ship_mesh.faces[i].b],
                g_ship_mesh.verts[g_ship_mesh.faces[i].c]
            };
            float px[3], py[3];
            for (int k = 0; k < 3; k++) {
                float rx = p[k].x * c - p[k].z * s;
                float ry = p[k].x * s + p[k].z * c;
                px[k] = sx + rx * (8.0f * scale);
                py[k] = sy + ry * (8.0f * scale) - p[k].y * (3.0f * scale);
            }
            fill_tri(ren, px[0], py[0], px[1], py[1], px[2], py[2], hull_col);
        }
        return;
    }

    /* Procedural 2.5D Ship Hull */
    float bow_x = sx + c * len,       bow_y = sy + s * len;
    float stn_x = sx - c * (len*0.8f), stn_y = sy - s * (len*0.8f);
    float lf_x  = sx + c * (len*0.2f) - s * wid, lf_y = sy + s * (len*0.2f) + c * wid;
    float rt_x  = sx + c * (len*0.2f) + s * wid, rt_y = sy + s * (len*0.2f) - c * wid;
    float bl_x  = stn_x - s * (wid*0.75f), bl_y = stn_y + c * (wid*0.75f);
    float br_x  = stn_x + s * (wid*0.75f), br_y = stn_y - c * (wid*0.75f);

    fill_tri(ren, bow_x, bow_y, lf_x, lf_y, rt_x, rt_y, hull_col);
    fill_tri(ren, lf_x, lf_y, bl_x, bl_y, rt_x, rt_y, hull_col);
    fill_tri(ren, rt_x, rt_y, bl_x, bl_y, br_x, br_y, hull_col);

    /* Sails (1 for Sloop, 2 for Brigantine, 3 for Galleon) */
    int masts = ship_class + 1;
    for (int m = 0; m < masts; m++) {
        float offset = (m == 0) ? 0.1f : ((m == 1) ? -0.35f : 0.45f);
        float mx = sx + c * (len * offset);
        float my = sy + s * (len * offset);
        float sw = wid * 1.25f;
        float billow = len * 0.25f;
        fill_tri(ren,
                 mx - s * sw, my + c * sw,
                 mx + s * sw, my - c * sw,
                 mx + c * billow, my + s * billow,
                 sail_col);
    }
}

void models_draw_island(SDL_Renderer *ren, const Island *isl, float cam_x, float cam_y, float zoom) {
    float sx = (isl->x - cam_x) * zoom + SCREEN_W * 0.5f;
    float sy = (isl->y - cam_y) * zoom + SCREEN_H * 0.5f;
    float r  = isl->radius * zoom;

    if (sx + r * 1.6f < 0 || sx - r * 1.6f > SCREEN_W ||
        sy + r * 1.6f < 0 || sy - r * 1.6f > SCREEN_H) return;

    SDL_Color shallow = {46, 152, 160, 255};
    SDL_Color sand    = {224, 198, 138, 255};
    SDL_Color land    = {102, 154, 72, 255};
    SDL_Color peak    = {68, 108, 48, 255};
    SDL_Color lagoon  = {26, 118, 134, 255};

    if (isl->region == REGION_SE) {
        shallow = (SDL_Color){68, 60, 82, 255};
        sand    = (SDL_Color){92, 84, 88, 255};
        land    = (SDL_Color){64, 54, 58, 255};
        peak    = (SDL_Color){214, 78, 32, 255}; /* lava/volcanic */
        lagoon  = (SDL_Color){168, 48, 24, 255};
    }

    switch (isl->geo) {
        case GEO_RING_ATOLL:
        case GEO_CALDERA_RING:
            fill_poly_ring(ren, sx, sy, r * 1.18f, r * 1.18f, 16, 0, 6.2831f, 0.08f, isl->seed, shallow);
            fill_poly_ring(ren, sx, sy, r, r, 16, 0, 6.2831f, 0.10f, isl->seed, sand);
            fill_poly_ring(ren, sx, sy, r * 0.85f, r * 0.85f, 16, 0, 6.2831f, 0.10f, isl->seed, land);
            fill_poly_ring(ren, sx, sy, r * 0.45f, r * 0.45f, 12, 0, 6.2831f, 0.05f, isl->seed, lagoon);
            break;

        case GEO_CRESCENT_BAY:
            fill_poly_ring(ren, sx, sy, r * 1.15f, r * 1.15f, 16, 0, 6.2831f, 0.08f, isl->seed, shallow);
            fill_poly_ring(ren, sx, sy, r, r, 16, 0, 6.2831f, 0.12f, isl->seed, sand);
            fill_poly_ring(ren, sx, sy, r * 0.86f, r * 0.86f, 16, 0, 6.2831f, 0.12f, isl->seed, land);
            fill_poly_ring(ren, sx + r * 0.38f, sy + r * 0.2f, r * 0.55f, r * 0.50f, 12, 0, 6.2831f, 0.05f, isl->seed, lagoon);
            break;

        case GEO_TWIN_PENINSULAS:
            fill_poly_ring(ren, sx - r*0.35f, sy, r*0.85f, r*0.55f, 12, 0, 6.2831f, 0.1f, isl->seed, shallow);
            fill_poly_ring(ren, sx + r*0.35f, sy + r*0.15f, r*0.85f, r*0.55f, 12, 0, 6.2831f, 0.1f, isl->seed+1, shallow);
            fill_poly_ring(ren, sx - r*0.35f, sy, r*0.72f, r*0.44f, 12, 0, 6.2831f, 0.12f, isl->seed, sand);
            fill_poly_ring(ren, sx + r*0.35f, sy + r*0.15f, r*0.72f, r*0.44f, 12, 0, 6.2831f, 0.12f, isl->seed+1, sand);
            fill_poly_ring(ren, sx - r*0.35f, sy, r*0.58f, r*0.34f, 12, 0, 6.2831f, 0.1f, isl->seed, land);
            fill_poly_ring(ren, sx + r*0.35f, sy + r*0.15f, r*0.58f, r*0.34f, 12, 0, 6.2831f, 0.1f, isl->seed+1, land);
            break;

        case GEO_ARCHIPELAGO:
            for (int k = 0; k < 3; k++) {
                float ox = (k == 0) ? -r*0.4f : ((k == 1) ? r*0.42f : 0.0f);
                float oy = (k == 0) ? -r*0.25f : ((k == 1) ? -r*0.1f : r*0.38f);
                float sr = r * (k == 0 ? 0.55f : 0.45f);
                fill_poly_ring(ren, sx + ox, sy + oy, sr*1.15f, sr*1.15f, 10, 0, 6.2831f, 0.1f, isl->seed+k, shallow);
                fill_poly_ring(ren, sx + ox, sy + oy, sr, sr, 10, 0, 6.2831f, 0.12f, isl->seed+k, sand);
                fill_poly_ring(ren, sx + ox, sy + oy, sr*0.8f, sr*0.8f, 10, 0, 6.2831f, 0.1f, isl->seed+k, land);
            }
            break;

        case GEO_SPLIT_STRAIT:
            fill_poly_ring(ren, sx, sy - r*0.42f, r*0.95f, r*0.42f, 12, 0, 6.2831f, 0.1f, isl->seed, sand);
            fill_poly_ring(ren, sx, sy + r*0.42f, r*0.95f, r*0.42f, 12, 0, 6.2831f, 0.1f, isl->seed+2, sand);
            fill_poly_ring(ren, sx, sy - r*0.42f, r*0.80f, r*0.32f, 12, 0, 6.2831f, 0.1f, isl->seed, land);
            fill_poly_ring(ren, sx, sy + r*0.42f, r*0.80f, r*0.32f, 12, 0, 6.2831f, 0.1f, isl->seed+2, land);
            break;

        default: /* HOOK_SPIT, PENINSULA, VOLCANIC_PEAK */
            fill_poly_ring(ren, sx, sy, r * 1.15f, r * 1.05f, 14, 0, 6.2831f, 0.12f, isl->seed, shallow);
            fill_poly_ring(ren, sx, sy, r, r * 0.88f, 14, 0, 6.2831f, 0.15f, isl->seed, sand);
            fill_poly_ring(ren, sx, sy, r * 0.82f, r * 0.72f, 14, 0, 6.2831f, 0.14f, isl->seed, land);
            fill_poly_ring(ren, sx, sy, r * 0.38f, r * 0.34f, 10, 0, 6.2831f, 0.10f, isl->seed, peak);
            break;
    }

    /* Base flag marker if settled */
    if (isl->base_settled) {
        SDL_Rect pole = {(int)sx - 1, (int)sy - 14, 2, 14};
        SDL_Rect flag = {(int)sx + 1, (int)sy - 14, 9, 6};
        SDL_SetRenderDrawColor(ren, 240, 240, 240, 255);
        SDL_RenderFillRect(ren, &pole);
        SDL_SetRenderDrawColor(ren, 16, 185, 129, 255);
        SDL_RenderFillRect(ren, &flag);
    }
}
