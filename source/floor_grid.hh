#pragma once
#include "psyqo/vector.hh"
#include "psyqo/fixed-point.hh"

using namespace psyqo::fixed_point_literals;

namespace floor_grid {

static constexpr psyqo::Vec2 floor_grid[] = {
	{0.0_fp, 0.0_fp},
	{1.0_fp, 0.0_fp},
	{2.0_fp, 0.0_fp},
	{3.0_fp, 0.0_fp},
	{4.0_fp, 0.0_fp},
	{5.0_fp, 0.0_fp},
	{6.0_fp, 0.0_fp},
	{7.0_fp, 0.0_fp},
	{8.0_fp, 0.0_fp}
};

static constexpr uint16_t indices[] = {
	0, 1, 2, 3, 4, 5, 6, 7, 8
};

} // namespace floor_grid
