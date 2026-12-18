#ifndef MODELS_H
#define MODELS_H

#include <SDL2/SDL.h>
#include "types.h"

#define MAX_OBJ_VERTS 256
#define MAX_OBJ_FACES 256
#define MAX_RENDER_TRIS 2048

typedef struct {
    float x, y, z;
} Vec3;

typedef struct {
    float x, y, z;
    float yaw;
    float pitch;
    float fov;
} Camera3D;

typedef struct {
    int vert_count;
    int face_count;
    Vec3 verts[MAX_OBJ_VERTS];
    int faces[MAX_OBJ_FACES][3];
    bool loaded_from_file;
} MeshModel;

void models_init(void);

/* 3D Frame Queue (Painter's Algorithm depth-sorted triangles) */
void r3d_begin_frame(const Camera3D *cam);
void r3d_push_tri(Vec3 a, Vec3 b, Vec3 c, SDL_Color col);
void r3d_push_quad(Vec3 a, Vec3 b, Vec3 c, Vec3 d, SDL_Color col);
void r3d_push_box(Vec3 center, float sx, float sy, float sz, float yaw, SDL_Color col);
void r3d_flush(SDL_Renderer *ren);
bool r3d_project_point(const Camera3D *cam, Vec3 p, float *out_x, float *out_y, float *out_z);

/* 3D Entity Builders */
void r3d_draw_ocean_and_sky(SDL_Renderer *ren, const Camera3D *cam, RegionId reg);
void r3d_add_ship(float wx, float wy, float wz, float yaw, float scale,
                  SDL_Color hull_col, SDL_Color sail_col, int ship_class);
void r3d_add_island(const Island *isl);
void r3d_add_pirate(float wx, float wy, float wz, float yaw,
                    SDL_Color skin, SDL_Color coat, SDL_Color hat, bool swinging);
void r3d_add_house(float wx, float wy, float wz, float yaw, SDL_Color wall, SDL_Color roof);
void r3d_add_palm(float wx, float wy, float wz);
void r3d_draw_health_bar(SDL_Renderer *ren, int x, int y, int w, int h, int hp, int max_hp);

#endif
