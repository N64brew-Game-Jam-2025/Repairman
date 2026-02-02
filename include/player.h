#ifndef GAME_PLAYER_H
#define GAME_PLAYER_H

#include <libdragon.h>

typedef enum {
	COEFF_GROUND,
	COEFF_AIR
} coeff_t;

typedef enum {
	P_RELEASED_JMP = (1 << 0),
	P_CAN_DBL_JMP = (1 << 1),
	P_CAN_DASH = (1 << 2)
} player_flags_t;

typedef struct {
	float walk_accel;
	float walk_spd_max;
	float walk_fric;
	float gravity;
	float fall_spd_divisor;
	float jmp_spd;
	float jmp_dbl_spd;
	float fall_spd_max;
	float strafe_air_accel;
	float strafe_air_spd_max;
	float strafe_air_fric;
	float dash_spd;
	float dash_air_spd;
	player_flags_t flags;
	int dash_timer;
	int dash_x_try;
	int dash_y_try;
	int x_press_last;
	int y_press_last;
} player_stat_t;

void player_default(player_stat_t *out);

void player_adjust(player_stat_t *out, float delta_time);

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
	);

#endif
