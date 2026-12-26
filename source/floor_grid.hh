#pragma once
#include <EASTL/array.h>
#include "psyqo/vector.hh"
#include "psyqo/fixed-point.hh"
#include "psyqo/trigonometry.hh"

using namespace psyqo::fixed_point_literals;

namespace floor_grid {


typedef struct Grid {
	// 5 x 5 line grid (20 vertices)
	eastl::array<psyqo::Vec3, 20> vertices = {{
		{-2.0_fp, 0.0_fp,-3.0_fp},
		{-2.0_fp, 0.0_fp, 3.0_fp},
		{-1.0_fp, 0.0_fp,-3.0_fp},
		{-1.0_fp, 0.0_fp, 3.0_fp},
		{ 0.0_fp, 0.0_fp,-3.0_fp},
		{ 0.0_fp, 0.0_fp, 3.0_fp},
		{ 1.0_fp, 0.0_fp,-3.0_fp},
		{ 1.0_fp, 0.0_fp, 3.0_fp},
		{ 2.0_fp, 0.0_fp,-3.0_fp},
		{ 2.0_fp, 0.0_fp, 3.0_fp},
		{-3.0_fp, 0.0_fp,-2.0_fp},
		{ 3.0_fp, 0.0_fp,-2.0_fp},
		{-3.0_fp, 0.0_fp,-1.0_fp},
		{ 3.0_fp, 0.0_fp,-1.0_fp},
		{-3.0_fp, 0.0_fp, 0.0_fp},
		{ 3.0_fp, 0.0_fp, 0.0_fp},
		{-3.0_fp, 0.0_fp, 1.0_fp},
		{ 3.0_fp, 0.0_fp, 1.0_fp},
		{-3.0_fp, 0.0_fp, 2.0_fp},
		{ 3.0_fp, 0.0_fp, 2.0_fp}
	}};
	psyqo::Vec3 position = {0.0_fp, 0.0_fp, 0.0_fp};
	psyqo::Angle x_rot = psyqo::Angle(0.0);
	psyqo::Angle y_rot = psyqo::Angle(0.0);
	psyqo::Angle z_rot = psyqo::Angle(0.0);
	psyqo::Vec3 scale = {1.0_fp, 1.0_fp, 1.0_fp};
} Grid;

void scale(Grid &grid, psyqo::Vec3 factor);

} // namespace floor_grid
