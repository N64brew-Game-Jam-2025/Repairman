#include <libdragon.h>
#include <t3d/t3d.h>
#include <t3d/t3dmath.h>
#include <t3d/t3dmodel.h>
#include <t3d/t3dskeleton.h>
#include <t3d/t3danim.h>

#include "camera.h"
#include "constant.h"
#include "player.h"
#include "raycast.h"
#include "level/level.h"

#define FRAMEBUFFER_COUNT 3
#define PLAYER_SPAWN (fm_vec3_t){{0.0f, 267.349f, 0.0f}}
#define ITEM_SPAWN_LOCS 16
#define ITEMS_TOTAL 6
#define ENEMIES_MAX 5
#define MIXER_CHANNELS 12

static const fm_vec3_t item_spawn[ITEM_SPAWN_LOCS] = {
	(fm_vec3_t){{-517.797f, 267.349f, -936.021f}},
	(fm_vec3_t){{504.600f, 267.349f, -788.466f}},
	(fm_vec3_t){{-25.563f, -250.138f, -577.765f}},
	(fm_vec3_t){{2030.564f, 190.541f, -360.427f}},
	(fm_vec3_t){{-80.521f, -810.164f, 2911.550f}},
	(fm_vec3_t){{563.622f, -608.657f, 2088.139f}},
	(fm_vec3_t){{1403.010f, 527.054f, 2794.937f}},
	(fm_vec3_t){{297.093f, 1951.756f, 2321.872f}},
	(fm_vec3_t){{1932.238f, 952.219f, 105.241f}},
	(fm_vec3_t){{144.450f, 1172.170f, 15.070f}},
	(fm_vec3_t){{0.508f, 1324.378f, 1705.739f}},
	(fm_vec3_t){{47.994f, 571.581f, 2231.968f}},
	(fm_vec3_t){{-2995.041f, 511.581f, -729.574f}},
	(fm_vec3_t){{-1688.484f, 513.875f, -1557.255f}},
	(fm_vec3_t){{-3767.669f, 502.708f, -1839.215f}},
	(fm_vec3_t){{-367.751f, 1180.245f, -1020.126f}}
};

typedef enum {
	WRENCH,
	GUN,
	FLAMETHROWER
} weapon_t;

typedef struct {
	weapon_t type;
	T3DModel *model;
	T3DSkeleton *skeleton;
	T3DAnim *idle;
	T3DAnim *attack;
	rspq_block_t *dpl;
} weapon_props_t;

uint32_t *random_spawns()
{
	static uint32_t result[ITEMS_TOTAL];

	for (int i = 0; i < ITEMS_TOTAL; i++) {
	retry:
		uint32_t r = (uint32_t)rand() % ITEM_SPAWN_LOCS;

		for (int j = 0; j < i; j++) {
			if (result[j] == r) goto retry;
		}

		result[i] = r;
	}
	return result;
}

bool is_facing(fm_vec3_t *p, fm_vec3_t *q, float degrees)
{
	const float dot = fm_vec3_dot(p, q);
	const float p_len = fm_vec3_len(p);
	const float q_len = fm_vec3_len(q);

	const float r = dot / (p_len * q_len);

	return r > fm_cosf(T3D_DEG_TO_RAD(degrees / 2.0f));
}

int main()
{
	asset_init_compression(2);
	dfs_init(DFS_DEFAULT_LOCATION);

	display_init(
		RESOLUTION_320x240,
		DEPTH_16_BPP,
		FRAMEBUFFER_COUNT,
		GAMMA_NONE,
		FILTERS_RESAMPLE_ANTIALIAS
		);
	rdpq_init();

	joypad_init();

	audio_init(48000, 4);
	mixer_init(MIXER_CHANNELS);
	wav64_init_compression(3);

	t3d_init((T3DInitParams){});
	rdpq_text_register_font(
		FONT_BUILTIN_DEBUG_MONO,
		rdpq_font_load_builtin(FONT_BUILTIN_DEBUG_MONO)
		);

	srand(getentropy32());

	T3DViewport viewport = t3d_viewport_create_buffered(FRAMEBUFFER_COUNT);

	// ^C ^V, a game jam dev's best friend...
	T3DMat4FP *level_mat_fp = malloc_uncached(sizeof(T3DMat4FP));
	t3d_mat4fp_from_srt_euler(
		level_mat_fp,
		(float[3]){1.0f, 1.0f, 1.0f},
		(float[3]){0.0f, 0.0f, 0.0f},
		(float[3]){0.0f, 0.0f, 0.0f}
		);
	T3DModel *level_model = t3d_model_load("rom:/models/level/level.t3dm");
	rspq_block_t *dpl_level;
	rspq_block_begin();
	t3d_matrix_push(level_mat_fp);
	t3d_model_draw(level_model);
	t3d_matrix_pop(1);
	dpl_level = rspq_block_end();

	T3DMat4FP *item_glow_fp = malloc_uncached(sizeof(T3DMat4FP) * ITEMS_TOTAL);
	for (int i = 0; i < ITEMS_TOTAL; i++) {
		t3d_mat4fp_from_srt_euler(
			&item_glow_fp[i],
			(float[3]){1.0f, 1.0f, 1.0f},
			(float[3]){0.0f, 0.0f, 0.0f},
			(float[3]){0.0f, 0.0f, 0.0f}
			);
	}
	T3DModel *item_model = t3d_model_load("rom:/models/item.t3dm");
	rspq_block_t *dpl_item;
	rspq_block_begin();
	t3d_model_draw(item_model);
	dpl_item = rspq_block_end();

	T3DMat4FP *health_mat_fp = malloc_uncached(sizeof(T3DMat4FP));
	t3d_mat4fp_from_srt_euler(
		health_mat_fp,
		(float[3]){1.0f, 1.0f, 1.0f},
		(float[3]){0.0f, 0.0f, 0.0f},
		(float[3]){0.0f, 0.0f, 0.0f}
		);
	T3DModel *health_model = t3d_model_load("rom:/models/health.t3dm");
	rspq_block_t *dpl_health;
	rspq_block_begin();
	t3d_model_draw(health_model);
	dpl_health = rspq_block_end();

	T3DMat4FP *fixables_mat_fp = malloc_uncached(sizeof(T3DMat4FP) * 3);

	t3d_mat4fp_from_srt_euler(
		&fixables_mat_fp[0],
		(float[3]){0.1f, 0.1f, 0.1f},
		(float[3]){0.0f, 0.0f, 0.0f},
		(float[3]){0.0f, 0.0f, 0.0f}
		);
	T3DModel *bolt_model = t3d_model_load("rom:/models/bolt.t3dm");
	rspq_block_t *dpl_bolt;
	rspq_block_begin();
	t3d_model_draw(bolt_model);
	dpl_bolt = rspq_block_end();

	t3d_mat4fp_from_srt_euler(
		&fixables_mat_fp[1],
		(float[3]){0.1f, 0.1f, 0.1f},
		(float[3]){0.0f, 0.0f, 0.0f},
		(float[3]){0.0f, 0.0f, 0.0f}
		);
	T3DModel *fence_model = t3d_model_load("rom:/models/fence.t3dm");
	rspq_block_t *dpl_fence;
	rspq_block_begin();
	t3d_model_draw(fence_model);
	dpl_fence = rspq_block_end();

	t3d_mat4fp_from_srt_euler(
		&fixables_mat_fp[2],
		(float[3]){0.1f, 0.1f, 0.1f},
		(float[3]){0.0f, 0.0f, 0.0f},
		(float[3]){0.0f, 0.0f, 0.0f}
		);
	T3DModel *wire_model = t3d_model_load("rom:/models/wire.t3dm");
	rspq_block_t *dpl_wire;
	rspq_block_begin();
	t3d_model_draw(wire_model);
	dpl_wire = rspq_block_end();

	fm_mat4_t weapon_mat;
	fm_mat4_from_srt_euler(
		&weapon_mat,
		&(fm_vec3_t){{0.1f, 0.1f, 0.1f}},
		(float[3]){0.0f, T3D_DEG_TO_RAD(180.0f), 0.0f},
		&ZERO_3D
		);

	T3DMat4FP *weapon_mat_fp[3];
	for (int i = 0; i < 3; i++) {
		weapon_mat_fp[i] = malloc_uncached(sizeof(T3DMat4FP) * FRAMEBUFFER_COUNT);
		for (int j = 0; j < FRAMEBUFFER_COUNT; j++) {
			t3d_mat4fp_from_srt_euler(
				&weapon_mat_fp[i][j],
				(float[3]){0.1f, 0.1f, 0.1f},
				(float[3]){0.0f, 0.0f, 0.0f},
				(float[3]){0.0f, 0.0f, 0.0f}
				);
		}
	}

	T3DModel *wrench_model = t3d_model_load("rom:/models/wrench.t3dm");
	T3DSkeleton wrench_skeleton = t3d_skeleton_create_buffered(wrench_model, FRAMEBUFFER_COUNT);
	T3DAnim wrench_idle = t3d_anim_create(wrench_model, "Idle");
	t3d_anim_attach(&wrench_idle, &wrench_skeleton);
	T3DAnim wrench_attack = t3d_anim_create(wrench_model, "Attack");
	t3d_anim_set_looping(&wrench_attack, false);
	t3d_anim_set_playing(&wrench_attack, false);
	t3d_anim_attach(&wrench_attack, &wrench_skeleton);
	rspq_block_t *dpl_wrench;
	rspq_block_begin();
	t3d_model_draw_skinned(wrench_model, &wrench_skeleton);
	dpl_wrench = rspq_block_end();
	weapon_props_t wrench_props = {
		.type = WRENCH,
		.model = wrench_model,
		.skeleton = &wrench_skeleton,
		.idle = &wrench_idle,
		.attack = &wrench_attack,
		.dpl = dpl_wrench
	};

	T3DModel *gun_model = t3d_model_load("rom:/models/gun.t3dm");
	T3DSkeleton gun_skeleton = t3d_skeleton_create_buffered(gun_model, FRAMEBUFFER_COUNT);
	T3DAnim gun_idle = t3d_anim_create(gun_model, "Idle");
	t3d_anim_attach(&gun_idle, &gun_skeleton);
	T3DAnim gun_attack = t3d_anim_create(gun_model, "Attack");
	t3d_anim_set_looping(&gun_attack, false);
	t3d_anim_set_playing(&gun_attack, false);
	t3d_anim_attach(&gun_attack, &gun_skeleton);
	rspq_block_t *dpl_gun;
	rspq_block_begin();
	t3d_model_draw_skinned(gun_model, &gun_skeleton);
	dpl_gun = rspq_block_end();
	weapon_props_t gun_props = {
		.type = GUN,
		.model = gun_model,
		.skeleton = &gun_skeleton,
		.idle = &gun_idle,
		.attack = &gun_attack,
		.dpl = dpl_gun
	};

	T3DModel *flamethrower_model = t3d_model_load("rom:/models/flamethrower.t3dm");
	T3DSkeleton flamethrower_skeleton = t3d_skeleton_create_buffered(flamethrower_model, FRAMEBUFFER_COUNT);
	T3DAnim flamethrower_idle = t3d_anim_create(flamethrower_model, "Idle");
	t3d_anim_attach(&flamethrower_idle, &flamethrower_skeleton);
	T3DAnim flamethrower_attack = t3d_anim_create(flamethrower_model, "Attack");
	t3d_anim_set_looping(&flamethrower_attack, true);
	t3d_anim_set_playing(&flamethrower_attack, false);
	t3d_anim_attach(&flamethrower_attack, &flamethrower_skeleton);
	rspq_block_t *dpl_flamethrower;
	rspq_block_begin();
	t3d_model_draw_skinned(flamethrower_model, &flamethrower_skeleton);
	dpl_flamethrower = rspq_block_end();
	weapon_props_t flamethrower_props = {
		.type = FLAMETHROWER,
		.model = flamethrower_model,
		.skeleton = &flamethrower_skeleton,
		.idle = &flamethrower_idle,
		.attack = &flamethrower_attack,
		.dpl = dpl_flamethrower
	};

	fm_vec3_t weapon_size[3] = {
		(fm_vec3_t){{0.1f, 0.1f, 0.1f}},
		(fm_vec3_t){{0.3f, 0.3f, 0.3f}},
		(fm_vec3_t){{0.3f, 0.3f, 0.3f}}
	};

	fm_mat4_t creatures_mat[ENEMIES_MAX];
	T3DMat4FP *creatures_mat_fp[ENEMIES_MAX];
	for (int i = 0; i < ENEMIES_MAX; i++)
		creatures_mat_fp[i] = malloc_uncached(sizeof(T3DMat4FP) * FRAMEBUFFER_COUNT);
	T3DModel *creature_model = t3d_model_load("rom:/models/creature.t3dm");
	T3DSkeleton creature_skeleton[ENEMIES_MAX];
	T3DAnim creature_walk[ENEMIES_MAX];
	T3DAnim creature_attack[ENEMIES_MAX];
	rspq_block_t *dpl_creature[ENEMIES_MAX];
	bool creature_attacking[ENEMIES_MAX];
	bool creature_hitbox[ENEMIES_MAX];
	for (int i = 0; i < ENEMIES_MAX; i++) {
		creature_attacking[i] = false;
		creature_hitbox[i] = true;
	}

	for (int i = 0; i < ENEMIES_MAX; i++) {
		fm_mat4_identity(&creatures_mat[i]);
		for (int j = 0; j < FRAMEBUFFER_COUNT; j++)
			t3d_mat4fp_identity(&creatures_mat_fp[i][j]);

		creature_skeleton[i] = t3d_skeleton_create_buffered(creature_model, FRAMEBUFFER_COUNT);
		creature_walk[i] = t3d_anim_create(creature_model, "Walk");
		creature_attack[i] = t3d_anim_create(creature_model, "Attack");

		t3d_anim_attach(&creature_walk[i], &creature_skeleton[i]);
		t3d_anim_set_looping(&creature_walk[i], true);
		t3d_anim_attach(&creature_attack[i], &creature_skeleton[i]);
		t3d_anim_set_looping(&creature_attack[i], false);
		t3d_anim_set_playing(&creature_attack[i], false);

		rspq_block_begin();
		t3d_model_draw_skinned(creature_model, &creature_skeleton[i]);
		dpl_creature[i] = rspq_block_end();
	}

	fm_vec3_t light_dir_vec = {{-1.0f, 1.0f, 1.0f}};
	fm_vec3_norm(&light_dir_vec, &light_dir_vec);

	wav64_t *wrench_wav, *gun_wav, *flamethrower_wav,
		*death_wav, *fix_wav, *health_wav, *hurt_wav;
	wrench_wav = wav64_load("rom:/sfx/wrench.wav64", NULL);
	gun_wav = wav64_load("rom:/sfx/gun.wav64", NULL);
	flamethrower_wav = wav64_load("rom:/sfx/flamethrower.wav64", NULL);
	wav64_set_loop(flamethrower_wav, true);
	death_wav = wav64_load("rom:/sfx/death.wav64", NULL);
	fix_wav = wav64_load("rom:/sfx/fix.wav64", NULL);
	health_wav = wav64_load("rom:/sfx/health.wav64", NULL);
	hurt_wav = wav64_load("rom:/sfx/hurt.wav64", NULL);

	// gotos? Uh oh
game_init:
	fm_mat4_from_srt_euler(
		&weapon_mat,
		&(fm_vec3_t){{0.1f, 0.1f, 0.1f}},
		(float[3]){0.0f, T3D_DEG_TO_RAD(180.0f), 0.0f},
		&ZERO_3D
		);

	player_stat_t player;
	player_default(&player);
	fm_vec3_t player_pos = PLAYER_SPAWN;
	fm_vec3_t player_vel = ZERO_3D;
	uint32_t player_health = 150;

	camera_t camera;
	camera_default(&camera, &player_pos);

	fm_vec3_t weapon_pos = player_pos;
	fm_vec3_add(&weapon_pos, &weapon_pos, &(camera.right));
	fm_vec3_add(&weapon_pos, &weapon_pos, &(camera.forward));

	const float item_radius_2 = 1000.0f;
	bool attacking = false;
	bool can_pick_up = true;
	int frame_index = 0;
	weapon_props_t *weapon_props = &wrench_props;
	weapon_props_t *weapon_unused_props[2] = {&gun_props, &flamethrower_props};

	uint32_t wave = 0;
	float enemy_spawn_rate = 10.0f;
	float enemy_counter = enemy_spawn_rate;
	uint32_t current_enemies = 0;

	bool play_wrench_sfx = true;

wave_begin:
	bool bolt_fixed = false;
	bool fence_fixed = false;
	bool wire_fixed = false;
	bool health_collected = false;

	fm_vec3_t fixables_pos[3];
	uint32_t *item_spawns = random_spawns();

	for (int i = 0; i < ITEMS_TOTAL; i++) {
		t3d_mat4fp_from_srt_euler(
			&item_glow_fp[i],
			(float[3]){1.0f, 1.0f, 1.0f},
			(float[3]){0.0f, 0.0f, 0.0f},
			item_spawn[item_spawns[i]].v
			);
	}

	int item_n = 0;
	for (int i = 0; i < 3; i++) {
		if (i == weapon_props->type) continue;
		for (int j = 0; j < FRAMEBUFFER_COUNT; j++) {
			t3d_mat4fp_from_srt_euler(
				&weapon_mat_fp[i][j],
				weapon_size[i].v,
				(float[3]){0.0f, 0.0f, 0.0f},
				item_spawn[item_spawns[item_n]].v
				);
		}
		item_n++;
	}
	for (int i = 0; i < 3; i++) {
		fixables_pos[i] = item_spawn[item_spawns[item_n]];
		fixables_pos[i].y += 20.0f;

		t3d_mat4fp_from_srt_euler(
			&fixables_mat_fp[i],
			(float[3]){0.8f, 0.8f, 0.8f},
			(float[3]){0.0f, 0.0f, 0.0f},
			fixables_pos[i].v
			);
		item_n++;
	}

	fm_vec3_t health_pos = item_spawn[item_spawns[item_n]];
	health_pos.y += 100.0f;

	t3d_mat4fp_from_srt_euler(
		health_mat_fp,
		(float[3]){0.4f, 0.4f, 0.4f},
		(float[3]){0.0f, 0.0f, 0.0f},
		health_pos.v
		);

	float delta_time = 1.0f / 60.0f;

	for (;;) {
		player_adjust(&player, delta_time);
		joypad_poll();
		const joypad_inputs_t inputs = joypad_get_inputs(JOYPAD_PORT_1);
		const joypad_buttons_t pressed = joypad_get_buttons_pressed(JOYPAD_PORT_1);
		const joypad_buttons_t released = joypad_get_buttons_released(JOYPAD_PORT_1);

		player_update(
			&player,
			&player_pos,
			&player_vel,
			&(camera.right),
			&(camera.forward),
			def_verts,
			def_tris,
			DEF_TRIS,
			&inputs,
			&pressed,
			&released
			);

		if (player_pos.y < -1500.0f) {
			player_pos = PLAYER_SPAWN;
			player_vel = ZERO_3D;
		}

		camera.pos = player_pos;
		camera.pos.y += CAMERA_HEIGHT;
		float turn = camera_look(&camera, &inputs);
		fm_quat_t h_rot;
		fm_quat_from_axis_angle(&h_rot, &UP_3D, turn);

		fm_vec3_t target;
		fm_vec3_add(&target, &camera.pos, &camera.target);

		fm_vec3_t front, side;
		fm_vec3_norm(&front, &camera.forward);
		fm_vec3_scale(&front, &front, 22.0f);
		fm_vec3_norm(&side, &camera.right);
		fm_vec3_scale(&side, &side, 10.0f);

		fm_mat4_rotate(&weapon_mat, &h_rot);
		weapon_mat.m[3][0] = camera.pos.x + front.x + side.x;
		weapon_mat.m[3][1] = camera.pos.y - 20.0f;
		weapon_mat.m[3][2] = camera.pos.z + front.z + side.z;

		fm_vec3_t health_distance;
		fm_vec3_sub(&health_distance, &item_spawn[item_spawns[5]], &player_pos);
		float health_distance_2 = fm_vec3_len2(&health_distance);
		if (!health_collected && health_distance_2 <= item_radius_2) {
			health_collected = true;
			player_health += 25;
			if (player_health > 200) player_health = 200;
			wav64_play(health_wav, 2);
		}

		for (int i = 0; i < 2; i++) {
			fm_vec3_t difference;
			fm_vec3_sub(&difference, &player_pos, &item_spawn[item_spawns[i]]);
			float distance_2 = fm_vec3_len2(&difference);
			if (distance_2 <= item_radius_2) {
				if (!can_pick_up) break;

				// I have no idea why all the weapons have different orientations
				// despite all facing the same way in blender...
				// So, just reorient them here

				fm_quat_t undo_rot;
				switch (weapon_props->type) {
				case WRENCH:
					fm_quat_from_axis_angle(
						&undo_rot,
						&UP_3D,
						T3D_DEG_TO_RAD(-180.0f)
						);
					break;
				case GUN:
					fm_quat_from_axis_angle(
						&undo_rot,
						&UP_3D,
						T3D_DEG_TO_RAD(90.0f)
						);
					break;
				case FLAMETHROWER:
					fm_quat_from_axis_angle(
						&undo_rot,
						&camera.right,
						T3D_DEG_TO_RAD(-90.0f)
						);
					fm_mat4_rotate(&weapon_mat, &undo_rot);

					fm_quat_from_axis_angle(
						&undo_rot,
						&UP_3D,
						T3D_DEG_TO_RAD(90.0f)
						);
					break;
				}
				fm_mat4_rotate(&weapon_mat, &undo_rot);

				t3d_anim_set_playing(weapon_props->attack, false);
				attacking = false;

				weapon_props_t *swap_var = weapon_props;
				weapon_props = weapon_unused_props[i];
				weapon_unused_props[i] = swap_var;

				fm_quat_t apply_rot;
				switch (weapon_props->type) {
				case WRENCH:
					fm_quat_from_axis_angle(
						&apply_rot,
						&UP_3D,
						T3D_DEG_TO_RAD(180.0f)
						);
					break;
				case GUN:
					fm_quat_from_axis_angle(
						&apply_rot,
						&UP_3D,
						T3D_DEG_TO_RAD(-90.0f)
						);
					break;
				case FLAMETHROWER:
					fm_quat_from_axis_angle(
						&apply_rot,
						&UP_3D,
						T3D_DEG_TO_RAD(-90.0f)
						);
					fm_mat4_rotate(&weapon_mat, &apply_rot);

					fm_quat_from_axis_angle(
						&apply_rot,
						&camera.right,
						T3D_DEG_TO_RAD(90.0f)
						);
					break;
				}
				fm_mat4_rotate(&weapon_mat, &apply_rot);

				for (int j = 0; j < FRAMEBUFFER_COUNT; j++) {
					t3d_mat4fp_from_srt_euler(
						&weapon_mat_fp[weapon_unused_props[i]->type][j],
						weapon_size[weapon_unused_props[i]->type].v,
						(float[3]){0.0f, 0.0f, 0.0f},
						item_spawn[item_spawns[i]].v
						);
				}

				can_pick_up = false;
				break;
			} else if (distance_2 > item_radius_2 && i == 1) {
				can_pick_up = true;
			}
		}

		const weapon_t weapon_current = weapon_props->type;
		t3d_mat4_to_fixed_3x4(&weapon_mat_fp[weapon_current][frame_index], &weapon_mat);

		if (weapon_current != FLAMETHROWER && pressed.z && !weapon_props->attack->isPlaying) {
			t3d_anim_set_playing(weapon_props->attack, true);
			t3d_anim_set_time(weapon_props->attack, 0.0f);
			attacking = true;
			play_wrench_sfx = true;
		} else if (weapon_current == FLAMETHROWER && inputs.btn.z) {
			t3d_anim_set_playing(weapon_props->attack, true);
			attacking = true;
		} else if (weapon_current == FLAMETHROWER && !inputs.btn.z) {
			t3d_anim_set_playing(weapon_props->attack, false);
			t3d_anim_set_time(weapon_props->attack, 0.0f);
			attacking = false;
		}

		bool kill_enemy = false;
		uint32_t enemy_dead = 0;
		switch (weapon_current) {
		case WRENCH:
			fm_vec3_t distance_b;
			fm_vec3_sub(&distance_b, &fixables_pos[0], &camera.pos);
			float distance_b_2 = fm_vec3_len2(&distance_b);

			bool facing_bolt = is_facing(&camera.forward, &distance_b, 120.0f);

			bool attack_is_out = attacking && weapon_props->attack->time > 16.0f * (1.0f / 60.0f);

			if (attack_is_out && play_wrench_sfx) {
				wav64_play(wrench_wav, 0);
				play_wrench_sfx = false;
			}

			if (!bolt_fixed) {
				bolt_fixed = attack_is_out && facing_bolt && distance_b_2 < 10000.0f;
				if (bolt_fixed) wav64_play(fix_wav, 4);
			}

			for (int i = 0; i < current_enemies; i++) {
				fm_vec3_t enemy_pos = (fm_vec3_t){{
						creatures_mat[i].m[3][0],
						creatures_mat[i].m[3][1],
						creatures_mat[i].m[3][2]
					}};
				fm_vec3_t enemy_distance;
				fm_vec3_sub(&enemy_distance, &enemy_pos, &camera.pos);
				float distance_enemy_2 = fm_vec3_len2(&enemy_distance);

				bool facing_enemy = is_facing(&camera.forward, &enemy_distance, 120.0f);

				kill_enemy = attack_is_out && facing_enemy && distance_enemy_2 < 10000.0f;
				if (kill_enemy) {
					enemy_dead = i;
					break;
				}
			}

			break;
		case GUN:
			fm_vec3_t distance_f;
			fm_vec3_sub(&distance_f, &fixables_pos[1], &camera.pos);
			float distance_f_2 = fm_vec3_len2(&distance_f);

			bool facing_fence = is_facing(&camera.forward, &distance_f, 15.0f);

			raycast_hit_t look = raycast(
				&camera.pos,
				&camera.forward,
				def_verts,
				def_tris,
				DEF_TRIS
				);

			bool no_wall = look.hit == RAYCAST_NO_HIT || look.distance * look.distance > distance_f_2;

			if (!fence_fixed) {
				fence_fixed = attacking && pressed.z && facing_fence && no_wall;
				if (fence_fixed) wav64_play(fix_wav, 4);
			}

			if (pressed.z)
				wav64_play(gun_wav, 0);

			for (int i = 0; i < current_enemies; i++) {
				fm_vec3_t enemy_pos = (fm_vec3_t){{
						creatures_mat[i].m[3][0],
						creatures_mat[i].m[3][1],
						creatures_mat[i].m[3][2]
					}};
				fm_vec3_t enemy_distance;
				fm_vec3_sub(&enemy_distance, &enemy_pos, &camera.pos);
				float distance_enemy_2 = fm_vec3_len2(&enemy_distance);

				bool no_wall_enemy = look.hit == RAYCAST_NO_HIT || look.distance * look.distance > distance_enemy_2;

				bool facing_enemy = is_facing(&camera.forward, &enemy_distance, 15.0f);

				kill_enemy = attacking && pressed.z && facing_enemy && no_wall_enemy;
				if (kill_enemy) {
					enemy_dead = i;
					break;
				}
			}

			break;
		case FLAMETHROWER:
			fm_vec3_t distance_w;
			fm_vec3_sub(&distance_w, &fixables_pos[2], &camera.pos);
			float distance_w_2 = fm_vec3_len2(&distance_w);

			bool facing_wire = is_facing(&camera.forward, &distance_w, 120.0f);

			if (!wire_fixed) {
				wire_fixed = attacking && facing_wire && distance_w_2 < 160000.0f;
				if (wire_fixed) wav64_play(fix_wav, 4);
			}

			if (pressed.z)
				wav64_play(flamethrower_wav, 0);

			if (released.z)
				mixer_ch_stop(0);

			for (int i = 0; i < current_enemies; i++) {
				fm_vec3_t enemy_pos = (fm_vec3_t){{
						creatures_mat[i].m[3][0],
						creatures_mat[i].m[3][1],
						creatures_mat[i].m[3][2]
					}};
				fm_vec3_t enemy_distance;
				fm_vec3_sub(&enemy_distance, &enemy_pos, &camera.pos);
				float distance_enemy_2 = fm_vec3_len2(&enemy_distance);

				bool facing_enemy = is_facing(&camera.forward, &enemy_distance, 120.0f);

				kill_enemy = attacking && facing_enemy && distance_enemy_2 < 160000.0f;
				if (kill_enemy) {
					enemy_dead = i;
					break;
				}
			}

			break;
		}
		if (kill_enemy) {
			if (mixer_ch_playing(7)) {
				mixer_ch_stop(6);
				mixer_ch_stop(7);
			}
			wav64_play(death_wav, 6);
			for (int i = enemy_dead + 1; i < current_enemies; i++) {
				creatures_mat[i - 1] = creatures_mat[i];
				t3d_anim_set_playing(&creature_attack[i - 1], creature_attack[i].isPlaying);
				t3d_anim_set_time(&creature_attack[i - 1], creature_attack[i].time);
				creature_attacking[i - 1] = creature_attacking[i];
				creature_hitbox[i - 1] = creature_hitbox[i];
			}
			current_enemies--;
		}

		enemy_counter -= delta_time;
		if (enemy_counter <= 0.0f) {
			enemy_counter = enemy_spawn_rate;
			if (current_enemies < ENEMIES_MAX) {
				fm_vec3_t enemy_spawn_loc = camera.pos;
				fm_vec3_t in_front = camera.forward;
				fm_vec3_scale(&in_front, &in_front, 600.0f);
				in_front.y += 50.0f;
				fm_vec3_add(&enemy_spawn_loc, &enemy_spawn_loc, &in_front);

				raycast_hit_t look_down = raycast(
					&enemy_spawn_loc,
					&DOWN_3D,
					def_verts,
					def_tris,
					DEF_TRIS
					);

				if (look_down.hit != RAYCAST_NO_HIT) {
					enemy_spawn_loc = look_down.intersection;
					enemy_spawn_loc.y += 50.0f;

					fm_mat4_from_srt_euler(
						&creatures_mat[current_enemies],
						&(fm_vec3_t){{0.3f, 0.3f, 0.3f}},
						(float[3]){T3D_DEG_TO_RAD(180.0f), 0.0f, 0.0f},
						&enemy_spawn_loc
						);
					for (int i = 0; i < FRAMEBUFFER_COUNT; i++)
						t3d_mat4_to_fixed(
							&creatures_mat_fp[current_enemies][i],
							&creatures_mat[current_enemies]
							);

					current_enemies++;
				}
			}
		}

		t3d_viewport_set_projection(&viewport, T3D_DEG_TO_RAD(85.0f), 10.0f, 4000.0f);
		t3d_viewport_look_at(&viewport, &camera.pos, &target, &UP_3D);

		t3d_anim_update(weapon_props->idle, delta_time);
		if (attacking) {
			t3d_anim_update(weapon_props->attack, delta_time);
			attacking = weapon_props->attack->isPlaying;
		}
		t3d_skeleton_update(weapon_props->skeleton);
		for (int i = 0; i < 2; i++) {
			t3d_anim_update(weapon_unused_props[i]->idle, delta_time);
			t3d_skeleton_update(weapon_unused_props[i]->skeleton);
		}

		for (int i = 0; i < current_enemies; i++) {
			fm_vec3_t creature_pos = (fm_vec3_t){{
					creatures_mat[i].m[3][0],
					creatures_mat[i].m[3][1],
					creatures_mat[i].m[3][2]
				}};

			fm_vec3_t diff;
			fm_vec3_sub(&diff, &camera.pos, &creature_pos);
			float diff_len_2 = fm_vec3_len2(&diff);
			if (diff_len_2 <= 4000.0f && !creature_attack[i].isPlaying) {
				t3d_anim_set_playing(&creature_attack[i], true);
				t3d_anim_set_time(&creature_attack[i], 0.0f);
				creature_attacking[i] = true;
				creature_hitbox[i] = true;
			} else if (!creature_attack[i].isPlaying) {
				fm_vec3_norm(&diff, &diff);
				fm_vec3_scale(&diff, &diff, 150.0f * delta_time);
				fm_vec3_add(&creature_pos, &diff, &creature_pos);
				creatures_mat[i].m[3][0] = creature_pos.x;
				creatures_mat[i].m[3][1] = creature_pos.y;
				creatures_mat[i].m[3][2] = creature_pos.z;
			}
			if (creature_attacking[i] && creature_hitbox[i] && creature_attack[i].time > 1.0f && diff_len_2 <= 6000.0f) {
				player_health -= 30;
				creature_hitbox[i] = false;
				wav64_play(hurt_wav, 8);
			}

			t3d_mat4_to_fixed(
				&creatures_mat_fp[i][frame_index],
				&creatures_mat[i]
				);

			t3d_anim_update(&creature_walk[i], delta_time);
			if (creature_attacking[i]) {
				t3d_anim_update(&creature_attack[i], delta_time);
				creature_attacking[i] = creature_attack[i].isPlaying;
			}
			t3d_skeleton_update(&creature_skeleton[i]);
		}

		rdpq_attach(display_get(), display_get_zbuf());
		t3d_frame_start();
		t3d_viewport_attach(&viewport);

		t3d_screen_clear_color(RGBA32(0x99, 0xAA, 0x99, 0xFF));
		t3d_screen_clear_depth();

		t3d_light_set_ambient((uint8_t[4]){0xBB, 0xBB, 0xBB, 0xFF});
		t3d_light_set_directional(0, (uint8_t[4]){0xEE, 0xAA, 0xAA, 0xFF}, &light_dir_vec);
		t3d_light_set_count(1);

		rspq_block_run(dpl_level);

		t3d_skeleton_use(weapon_props->skeleton);
		t3d_matrix_push(&weapon_mat_fp[weapon_current][frame_index]);
		rspq_block_run(weapon_props->dpl);
		t3d_matrix_pop(1);

		for (int i = 0; i < current_enemies; i++) {
			t3d_skeleton_use(&creature_skeleton[i]);
			t3d_matrix_push(&creatures_mat_fp[i][frame_index]);
			rspq_block_run(dpl_creature[i]);
			t3d_matrix_pop(1);
		}

		// More copy paste yaaaay

		if (!bolt_fixed) {
			t3d_matrix_push(&fixables_mat_fp[0]);
			rspq_block_run(dpl_bolt);
			t3d_matrix_pop(1);
			t3d_matrix_push(&item_glow_fp[2]);
			rspq_block_run(dpl_item);
			t3d_matrix_pop(1);
		}
		if (!fence_fixed) {
			t3d_matrix_push(&fixables_mat_fp[1]);
			rspq_block_run(dpl_fence);
			t3d_matrix_pop(1);
			t3d_matrix_push(&item_glow_fp[3]);
			rspq_block_run(dpl_item);
			t3d_matrix_pop(1);
		}
		if (!wire_fixed) {
			t3d_matrix_push(&fixables_mat_fp[2]);
			rspq_block_run(dpl_wire);
			t3d_matrix_pop(1);
			t3d_matrix_push(&item_glow_fp[4]);
			rspq_block_run(dpl_item);
			t3d_matrix_pop(1);
		}

		for (int i = 0; i < 2; i++) {
			t3d_skeleton_use(weapon_unused_props[i]->skeleton);
			t3d_matrix_push(&weapon_mat_fp[weapon_unused_props[i]->type][frame_index]);
			rspq_block_run(weapon_unused_props[i]->dpl);
			t3d_matrix_pop(1);
			t3d_matrix_push(&item_glow_fp[i]);
			rspq_block_run(dpl_item);
			t3d_matrix_pop(1);
		}

		if (!health_collected) {
			t3d_matrix_push(health_mat_fp);
			rspq_block_run(dpl_health);
			t3d_matrix_pop(1);
			t3d_matrix_push(&item_glow_fp[5]);
			rspq_block_run(dpl_item);
			t3d_matrix_pop(1);
		}

		rdpq_sync_pipe();
		rdpq_text_printf(NULL, FONT_BUILTIN_DEBUG_MONO, 20.0f, 20.0f,
				"Health: %ld",
				player_health);
		rdpq_text_printf(NULL, FONT_BUILTIN_DEBUG_MONO, 20.0f, 30.0f,
				"Wave: %ld",
				wave);

		rdpq_text_printf(NULL, FONT_BUILTIN_DEBUG_MONO, 20.0f, 40.0f,
				"Enemies: %ld",
				current_enemies);
		rdpq_text_printf(NULL, FONT_BUILTIN_DEBUG_MONO, 20.0f, 50.0f,
				"Enemy Spawn Counter: %.3f",
				enemy_counter);

		rdpq_detach_show();
		mixer_try_play();

		frame_index = (frame_index + 1) % FRAMEBUFFER_COUNT;
		delta_time = display_get_delta_time();

		if (player_health <= 0) goto game_init;
		if (bolt_fixed && fence_fixed && wire_fixed) {
			wave++;
			enemy_spawn_rate -= 0.2f;
			if (enemy_spawn_rate < 8.0f) enemy_spawn_rate = 8.0f;
			goto wave_begin;
		}
	}

	t3d_model_free(level_model);

	return 0;
}
