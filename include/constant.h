#ifndef GAME_CONSTANT_H
#define GAME_CONSTANT_H

#include <libdragon.h>

#define UP_3D (fm_vec3_t){{0.0f, 1.0f, 0.0f}}
#define RIGHT_3D (fm_vec3_t){{1.0f, 0.0f, 0.0f}}
#define FORWARD_3D (fm_vec3_t){{0.0f, 0.0f, -1.0f}}

#define DOWN_3D (fm_vec3_t){{0.0f, -1.0f, 0.0f}}
#define LEFT_3D (fm_vec3_t){{-1.0f, 0.0f, 0.0f}}
#define BACKWARD_3D (fm_vec3_t){{0.0f, 0.0f, 1.0f}}

#define ZERO_2D (fm_vec2_t){{0.0f, 0.0f}}
#define ZERO_3D (fm_vec3_t){{0.0f, 0.0f, 0.0f}}

#endif
