#pragma once
#include "psyqo/vector.hh"
#include "psyqo/fixed-point.hh"

using namespace psyqo::fixed_point_literals;

namespace floor_grid {

// 5 x 5 line grid (20 vertices)
static constexpr eastl::array<psyqo::Vec3, 20> grid = {{
	{-0.6_fp, 0.0_fp,-0.9_fp},
	{-0.6_fp, 0.0_fp, 0.9_fp},
	{-0.3_fp, 0.0_fp,-0.9_fp},
	{-0.3_fp, 0.0_fp, 0.9_fp},
	{ 0.0_fp, 0.0_fp,-0.9_fp},
	{ 0.0_fp, 0.0_fp, 0.9_fp},
	{ 0.3_fp, 0.0_fp,-0.9_fp},
	{ 0.3_fp, 0.0_fp, 0.9_fp},
	{ 0.6_fp, 0.0_fp,-0.9_fp},
	{ 0.6_fp, 0.0_fp, 0.9_fp},
	{-0.9_fp, 0.0_fp,-0.6_fp},
	{ 0.9_fp, 0.0_fp,-0.6_fp},
	{-0.9_fp, 0.0_fp,-0.3_fp},
	{ 0.9_fp, 0.0_fp,-0.3_fp},
	{-0.9_fp, 0.0_fp, 0.0_fp},
	{ 0.9_fp, 0.0_fp, 0.0_fp},
	{-0.9_fp, 0.0_fp, 0.3_fp},
	{ 0.9_fp, 0.0_fp, 0.3_fp},
	{-0.9_fp, 0.0_fp, 0.6_fp},
	{ 0.9_fp, 0.0_fp, 0.6_fp}
}};

typedef struct Grid {
	psyqo::Vec3 position;
	psyqo::Vec3 rotation;
	psyqo::Vec3 scale = {1.0_fp, 1.0_fp, 1.0_fp};
} Grid;

} // namespace floor_grid
