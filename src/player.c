#include <libdragon.h>
#include <t3d/t3d.h>
#include <t3d/t3dmath.h>

#include "player.h"

#include "camera.h"
#include "constant.h"
#include "raycast.h"
#include "rotate.h"

// How high to hover above ground to avoid floating point funniness
#define PLAYER_HOVER 1e-6

// How can you tell a network executive is lying? His lips move!
// (How far away from a ceiling a player bonks)
#define MAX_HEADROOM 10.0f

// How close to the wall the player can get
#define WALL_DISTANCE 30.0f

// How small the y component of a triangle's normal to be considered a wall
#define WALL_THRESHOLD 0.2f

// How far above the ground (plus PLAYER_HOVER) to glue player to ground
#define GROUND_THRESHOLD 10.0f

// How many frames to input a dash
#define DASH_WINDOW 0 // disable dash

// The angle an air dash sends the player
// This sends at a much greater angle than the define would suggest
// Probably something off about the quaternion rotate function
#define DASH_AIR_ANGLE T3D_DEG_TO_RAD(-0.45f)

void player_default(player_stat_t *out)
{
	float mult = 1.0f;
	out->walk_accel = 2.000f * mult;
	out->walk_spd_max = 12.00f * mult;
	out->walk_fric = 1.722f * mult;
	out->gravity = 0.366f * mult;
	out->fall_spd_divisor = 2.300f * mult;
	out->jmp_spd = 17.927f * mult;
	out->jmp_dbl_spd = 13.000f * mult;
	out->fall_spd_max = 105.282f * mult;
	out->strafe_air_accel = 0.724f * mult;
	out->strafe_air_spd_max = 7.700f * mult;
	out->strafe_air_fric = 1.267f * mult;
	out->dash_spd = 54.000f * mult;
	out->dash_air_spd = 38.000f * mult;
	out->flags = P_CAN_DBL_JMP | P_CAN_DASH;
	out->dash_timer = 0;
	out->dash_x_try = 0;
	out->dash_y_try = 0;
	out->x_press_last = 0;
	out->y_press_last = 0;
}

void player_adjust(player_stat_t *out, float delta_time)
{
	float mult = delta_time * 60.0f;
	out->walk_accel = 2.000f * mult;
	out->walk_spd_max = 12.00f * mult;
	out->walk_fric = 1.722f * mult;
	out->gravity = 0.366f * mult;
	out->fall_spd_divisor = 2.300f * mult;
	out->jmp_spd = 17.927f * mult;
	out->jmp_dbl_spd = 13.000f * mult;
	out->fall_spd_max = 105.282f * mult;
	out->strafe_air_accel = 0.724f * mult;
	out->strafe_air_spd_max = 7.700f * mult;
	out->strafe_air_fric = 1.267f * mult;
	out->dash_spd = 54.000f * mult;
	out->dash_air_spd = 38.000f * mult;
}

// Player movement code based on given physics and level geometry
// Not what I would consider robust but *shrug* good enough for a game jam
void player_update(
	player_stat_t *player,
	fm_vec3_t *pos,
	fm_vec3_t *vel,
	fm_vec3_t *camera_right,
	fm_vec3_t *camera_forward,
	const fm_vec3_t verts[],
	const uint32_t tris[][3],
	const int32_t tris_len,
	const joypad_inputs_t *inputs,
	const joypad_buttons_t *pressed,
	const joypad_buttons_t *released
	)
{
	fm_vec3_t camera_pos = *pos;
	camera_pos.y += CAMERA_HEIGHT;

	raycast_hit_t look_down = raycast(
		&camera_pos,
		&DOWN_3D,
		verts,
		tris,
		tris_len
		);
	raycast_hit_t look_up = raycast(
		&camera_pos,
		&UP_3D,
		verts,
		tris,
		tris_len
		);

	fm_vec3_t vel_normal;
	fm_vec3_norm(&vel_normal, vel);

	coeff_t physics_state = look_down.hit != RAYCAST_NO_HIT &&
		look_down.distance <= CAMERA_HEIGHT + PLAYER_HOVER + GROUND_THRESHOLD ?
		COEFF_GROUND : COEFF_AIR;
	float y_spd_unnormalized = 0.0f;

	if (physics_state == COEFF_GROUND && pressed->l) {
		physics_state = COEFF_AIR;
		vel->y += player->jmp_spd;
	} else if (physics_state == COEFF_AIR && pressed->l && player->flags & P_CAN_DBL_JMP) {
		player->flags &= 0xFFFFFFFF ^ P_CAN_DBL_JMP;
		vel->y = player->jmp_dbl_spd;
	} else if (physics_state == COEFF_AIR && released->l && vel->y > 0.0f &&
		!(player->flags & P_RELEASED_JMP)) {
		player->flags |= P_RELEASED_JMP;
		vel->y /= player->fall_spd_divisor;
	}

	float accel, spd_max, fric, dash;
	fm_vec3_t right, forward;
	switch (physics_state) {
	case COEFF_GROUND:
		accel = player->walk_accel;
		spd_max = player->walk_spd_max;
		fric = player->walk_fric;
		dash = player->dash_spd;

		*pos = look_down.intersection;
		pos->y += PLAYER_HOVER;
		player->flags |= P_CAN_DBL_JMP | P_CAN_DASH;
		player->flags &= 0xFFFFFFFF ^ P_RELEASED_JMP;

		fm_vec3_t normal;
		tri_normal(&normal, verts, tris, look_down.tri_index);

		fm_vec3_cross(&right, camera_right, &normal);
		fm_vec3_cross(&right, &normal, &right);

		fm_vec3_cross(&forward, camera_forward, &normal);
		fm_vec3_cross(&forward, &normal, &forward);
		break;

	case COEFF_AIR:
		accel = player->strafe_air_accel;
		spd_max = player->strafe_air_spd_max;
		fric = player->strafe_air_fric;
		dash = player->dash_air_spd;

		y_spd_unnormalized = look_up.hit == RAYCAST_NO_HIT ||
			look_up.distance > MAX_HEADROOM ?
			vel->y - player->gravity : -1.0f;
		vel->y = 0.0f;

		right = *camera_right;
		forward = *camera_forward;
		break;

	default:
		accel = 0.0f;
		spd_max = 0.0f;
		fric = 0.0f;
		dash = 0.0f;
		break;
	}

	const int x_input = inputs->btn.d_right - inputs->btn.d_left;
	const int y_input = inputs->btn.d_up - inputs->btn.d_down;
	const int x_press = pressed->d_right - pressed->d_left;
	const int y_press = pressed->d_up - pressed->d_down;

	float right_scale = (float)x_input;
	float forward_scale = (float)y_input;

	// Determine if player is double tapping a direction in order to dash
	// As well as a single frame leniency for diagonal input
	// There are probably better and more readable ways to handle this...
	// Oh well!
	bool dashing = false;
	if (player->dash_x_try != 0 && player->dash_y_try != 0) {
		dashing |= player->dash_x_try == x_press && player->dash_y_try == y_press;
		dashing |= player->dash_x_try == x_press && player->dash_y_try == player->y_press_last;
		dashing |= player->dash_x_try == player->x_press_last && player->dash_y_try == y_press;
	} else if (player->dash_x_try != 0) {
		dashing |= player->dash_x_try == x_press && y_press == 0;
	} else if (player->dash_y_try != 0) {
		dashing |= player->dash_x_try == 0 && player->dash_y_try == y_press;
	}

	if (dashing || player->dash_timer < 0 ||
		(player->dash_x_try != 0 && (player->dash_x_try + x_press == 0 ||
				(y_press != 0 && player->x_press_last == 0 && player->dash_y_try == 0))) ||
		(player->dash_y_try != 0 && (player->dash_y_try + y_press == 0 ||
				(x_press != 0 && player->y_press_last == 0 && player->dash_x_try == 0)))) {
		player->dash_x_try = 0;
		player->dash_y_try = 0;
		player->dash_timer = -1;
	}

	if (dashing) {
	} else if (player->dash_x_try == 0 && player->dash_y_try == 0) {
		player->dash_x_try = x_press;
		player->dash_y_try = y_press;
		player->dash_timer = x_press != 0 || y_press != 0 ? DASH_WINDOW : -1;
	} else if (player->dash_y_try == player->y_press_last && x_press != 0 && player->dash_x_try == 0) {
		player->dash_x_try = x_press;
	} else if (player->dash_x_try == player->x_press_last && y_press != 0 && player->dash_y_try == 0) {
		player->dash_y_try = y_press;
	}

	player->dash_timer--;
	player->x_press_last = x_press;
	player->y_press_last = y_press;

	fm_vec3_scale(&right, &right, right_scale);
	fm_vec3_scale(&forward, &forward, forward_scale);

	fm_vec3_t delta_velocity;
	fm_vec3_add(&delta_velocity, &right, &forward);
	fm_vec3_norm(&delta_velocity, &delta_velocity);
	fm_vec3_scale(&delta_velocity, &delta_velocity,
		dashing && player->flags & P_CAN_DASH ? dash : accel);
	fm_vec3_add(vel, vel, &delta_velocity);

	if (dashing && player->flags & P_CAN_DASH && physics_state == COEFF_AIR) {
		fm_vec3_t vel_rot_axis;
		fm_vec3_cross(&vel_rot_axis, vel, &UP_3D);
		fm_quat_t vel_rot;
		fm_quat_from_axis_angle(&vel_rot, &vel_rot_axis, DASH_AIR_ANGLE);
		rotate_with_quat(vel, vel, &vel_rot);
		player->flags &= 0xFFFFFFFF ^ P_CAN_DASH;
	}

	fm_vec3_t counter_force;
	fm_vec3_negate(&counter_force, vel);
	fm_vec3_norm(&counter_force, &counter_force);

	const float spd_current = fm_vec3_len(vel);
	const float spd_threshold = spd_max + accel + fric;

	if (spd_current > spd_max && spd_current < spd_threshold) {
		fm_vec3_scale(&counter_force, &counter_force, spd_current - spd_max);
	} else if (spd_current >= spd_threshold) {
		fm_vec3_scale(&counter_force, &counter_force, accel + fric);
	} else if (x_input == 0 && y_input == 0 && spd_current - fric < 0.0f) {
		fm_vec3_negate(&counter_force, vel);
	} else if (x_input == 0 && y_input == 0) {
		fm_vec3_scale(&counter_force, &counter_force, fric);
	} else {
		counter_force = ZERO_3D;
	}

	fm_vec3_add(vel, vel, &counter_force);
	vel->y += y_spd_unnormalized;

	fm_vec3_norm(&vel_normal, vel);

	raycast_hit_t look_to_pre = raycast(
		&camera_pos,
		&vel_normal,
		verts,
		tris,
		tris_len
		);

	fm_vec3_add(pos, pos, vel);

	camera_pos = *pos;
	camera_pos.y += CAMERA_HEIGHT;

	raycast_hit_t look_to_post = raycast(
		&camera_pos,
		&vel_normal,
		verts,
		tris,
		tris_len
		);

	if (look_to_pre.hit != RAYCAST_NO_HIT &&
		(look_to_pre.distance < WALL_DISTANCE ||
			((look_to_pre.tri_index == look_to_post.tri_index &&
				look_to_post.distance < WALL_DISTANCE)) ||
			(look_to_post.hit == RAYCAST_NO_HIT))) {
		fm_vec3_t wall_normal, wall_push_vec;
		tri_normal(&wall_normal, verts, tris, look_to_pre.tri_index);

		if (wall_normal.y <= WALL_THRESHOLD) {
			float y_old = pos->y;
			fm_vec3_scale(&wall_push_vec, &wall_normal, WALL_DISTANCE);
			fm_vec3_add(pos, &wall_push_vec, &look_to_pre.intersection);

			pos->y = y_old;
		}
	}
}
