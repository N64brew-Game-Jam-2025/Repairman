#include <libdragon.h>

#include "rotate.h"

void rotate_with_quat(fm_vec3_t *out, fm_vec3_t *in, fm_quat_t *q)
{
	fm_quat_t in_quat = (fm_quat_t){{in->x, in->y, in->z, 0.0f}};
	fm_quat_t q_prime;
	fm_quat_inverse(&q_prime, q);
	fm_quat_mul(&in_quat, q, &in_quat);
	fm_quat_mul(&in_quat, &in_quat, &q_prime);

	out->x = in_quat.x;
	out->y = in_quat.y;
	out->z = in_quat.z;
}
