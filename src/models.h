#ifndef MODELS_H
#define MODELS_H

#include <SDL2/SDL.h>
#include "types.h"

#define MAX_OBJ_VERTS 256
#define MAX_OBJ_FACES 256

typedef struct {
    float x, y, z;
} Vec3;

typedef struct {
    int a, b, c;
} TriFace;

typedef struct {
    int vert_count;
    int face_count;
    Vec3 verts[MAX_OBJ_VERTS];
    TriFace faces[MAX_OBJ_FACES];
    bool loaded_from_file;
} MeshModel;

void models_init(void);
void models_draw_ship(SDL_Renderer *ren, float sx, float sy, float angle,
                      float scale, SDL_Color hull_col, SDL_Color sail_col, int ship_class);
void models_draw_island(SDL_Renderer *ren, const Island *isl, float cam_x, float cam_y, float zoom);

#endif
