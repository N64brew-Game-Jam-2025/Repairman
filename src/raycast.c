#include <libdragon.h>

#include "raycast.h"

void tri_normal(
	fm_vec3_t *out,
	const fm_vec3_t verts[],
	const uint32_t tris[][3],
	const int index
	)
{
	fm_vec3_t ab, ac;
	fm_vec3_sub(&ab, &verts[tris[index][1]], &verts[tris[index][0]]);
	fm_vec3_sub(&ac, &verts[tris[index][2]], &verts[tris[index][0]]);
	fm_vec3_norm(&ab, &ab);
	fm_vec3_norm(&ac, &ac);
	fm_vec3_cross(out, &ab, &ac);
}

raycast_hit_t raycast(
	const fm_vec3_t *origin,
	const fm_vec3_t *direction,
	const fm_vec3_t verts[],
	const uint32_t tris[][3],
	const int32_t tris_len
	)
{
	raycast_hit_t result = { .hit = RAYCAST_NO_HIT };

	for (int32_t i = 0; i < tris_len; i++) {
		const fm_vec3_t *a = &verts[tris[i][0]];
		const fm_vec3_t *b = &verts[tris[i][1]];
		const fm_vec3_t *c = &verts[tris[i][2]];

		fm_vec3_t ab, ac, p_vec;
		fm_vec3_sub(&ab, b, a);
		fm_vec3_sub(&ac, c, a);
		fm_vec3_cross(&p_vec, direction, &ac);
		float determinant = fm_vec3_dot(&ab, &p_vec);
		if (determinant < RAYCAST_EPSILON) continue;

		fm_vec3_t t_vec;
		fm_vec3_sub(&t_vec, origin, a);
		float u = fm_vec3_dot(&t_vec, &p_vec) / determinant;
		if (u < 0.0f || u > 1.0f) continue;

		fm_vec3_t q_vec;
		fm_vec3_cross(&q_vec, &t_vec, &ab);
		float v = fm_vec3_dot(direction, &q_vec) / determinant;
		if (v < 0 || u + v > 1) continue;

		float t = fm_vec3_dot(&ac, &q_vec) / determinant;
		if (t < 0.0f) continue;
		if (result.hit != RAYCAST_NO_HIT && t > result.distance) continue;

		result.tri_index = i;
		result.distance = t;

		fm_vec3_t intersection;
		fm_vec3_scale(&intersection, direction, t);
		fm_vec3_add(&intersection, &intersection, origin);
		result.intersection = intersection;
	}

	return result;
}
