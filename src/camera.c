#include <libdragon.h>

#include "camera.h"

#include "constant.h"
#include "rotate.h"

float camera_look(camera_t *camera, const joypad_inputs_t *inputs)
{
	fm_vec2_t stick_pos = (fm_vec2_t){{
			(float)inputs->stick_x,
			(float)inputs->stick_y
		}};
	const float stick_len = fm_vec2_len(&stick_pos);

	fm_vec3_t *target = &(camera->target);
	fm_vec3_t *right = &(camera->right);
	fm_vec3_t *forward = &(camera->forward);

	fm_quat_t h_rot, v_rot, final_rot;

	if (stick_len > camera->stick_range) {
		fm_vec2_norm(&stick_pos, &stick_pos);
		fm_vec2_scale(&stick_pos, &stick_pos, camera->stick_range);
	} else if (stick_len <= camera->dead_zone) {
		stick_pos = ZERO_2D;
	}

	fm_quat_from_axis_angle(&h_rot, &UP_3D, stick_pos.x * LOOK_SPD * -1.0f);
	if ((target->y > CAMERA_THRESHOLD && stick_pos.y > 0.0f) ||
		(target->y < CAMERA_THRESHOLD * -1.0f && stick_pos.y < 0.0f))
		stick_pos.y = 0.0f;
	fm_quat_from_axis_angle(&v_rot, right, stick_pos.y * LOOK_SPD);
	fm_quat_mul(&final_rot, &h_rot, &v_rot);

	rotate_with_quat(right, right, &h_rot);
	rotate_with_quat(forward, forward, &h_rot);
	rotate_with_quat(target, target, &final_rot);

	return stick_pos.x * LOOK_SPD * -1.0f;
}
