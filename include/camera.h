#ifndef GAME_CAMERA_H
#define GAME_CAMERA_H

#include <libdragon.h>

#include "constant.h"

#define CAMERA_HEIGHT 50.0f
#define CAMERA_THRESHOLD 0.99f
#define LOOK_SPD 0.053f / 60.0f

typedef struct {
	fm_vec3_t pos;
	fm_vec3_t target;
	fm_vec3_t right;
	fm_vec3_t forward;
	float stick_range;
	float dead_zone;
} camera_t;

inline void camera_default(camera_t *out, fm_vec3_t *pos)
{
	out->pos = (fm_vec3_t){{pos->x, pos->y + CAMERA_HEIGHT, pos->z}};
	out->target = FORWARD_3D;
	out->right = RIGHT_3D;
	out->forward = FORWARD_3D;
	// TODO: Joystick calibration
	out->stick_range = (float)JOYPAD_RANGE_N64_STICK_MAX;
	out->dead_zone = 5.0f;
}

float camera_look(camera_t *camera, const joypad_inputs_t *inputs);
#endif
