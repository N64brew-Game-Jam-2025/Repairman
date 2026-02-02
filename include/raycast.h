#ifndef GAME_H_RAYCAST
#define GAME_H_RAYCAST

#include <libdragon.h>

#define RAYCAST_NO_HIT -1
#define RAYCAST_EPSILON 1e-8

typedef union {
	int32_t hit;
	struct {
		int32_t tri_index;
		float distance;
		fm_vec3_t intersection;
	};
} raycast_hit_t;

void tri_normal(
	fm_vec3_t *out,
	const fm_vec3_t verts[],
	const uint32_t tris[][3],
	const int index
	);

raycast_hit_t raycast(
	const fm_vec3_t *origin,
	const fm_vec3_t *direction,
	const fm_vec3_t verts[],
	const uint32_t tris[][3],
	const int32_t tris_len
	);

#endif
