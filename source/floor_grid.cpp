#include "floor_grid.hh"

namespace floor_grid {

void scale(Grid &grid, psyqo::Vec3 factor) {
	for (auto &vertex : grid.vertices) {
		vertex.x *= factor.x;
		vertex.y *= factor.y;
		vertex.z *= factor.z;
	}
	grid.scale = factor;
}

} // namespace floor_grid