#include "camera.hh"

namespace game_camera {

void look_at(Camera &camera, const psyqo::Vec3 &target) {
	psyqo::Vec3 forward = target - camera.position;
	auto largest = forward.x.abs();
	if (forward.y.abs() > largest) largest = forward.y.abs();
	if (forward.z.abs() > largest) largest = forward.z.abs();
	if (largest == 0.0_fp) return;

	// scale first to avoid fixed-point underflow for nearby targets.
	// only needed if the target is very close to the camera.
	// currently we have the target (player ball) at a locked safe mid distance.
//	forward /= largest;
	psyqo::SoftMath::normalizeVec3(&forward);

	// choose an alternate up vector when looking nearly vertically.
	psyqo::Vec3 up = { 0.0_fp, 1.0_fp, 0.0_fp };
	if (forward.y.abs() > 0.9_fp) {
		up = { 1.0_fp, 0.0_fp, 0.0_fp };
	}

	psyqo::Vec3 right;
	psyqo::SoftMath::crossProductVec3(up, forward, &right);
	psyqo::SoftMath::normalizeVec3(&right);
	psyqo::SoftMath::crossProductVec3(forward, right, &up);

	camera.orientation = {{
		{right.x, right.y, right.z},
		{up.x, up.y, up.z},
		{forward.x, forward.y, forward.z}
	}};
}

}
