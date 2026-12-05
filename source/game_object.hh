#pragma once

#include "psyqo/trigonometry.hh"
#include "psyqo/ordering-table.hh"
#include "gbl_parser.hh"
#include "psyqo/vector.hh"
#include "psyqo/fixed-point.hh"
#include "texture.hh"

#define SMALL_MODEL_MAX_VERTICES (512)
#define SMALL_MODEL_MAX_INDICES (1024)

using namespace psyqo::fixed_point_literals;

namespace game_object {

typedef struct Mesh {
	eastl::string name;
	psyqo::Vec3 *vertices = nullptr;
	uint16_t *indices = nullptr;
	psyqo::Vec2 *texcoords = nullptr;
	psyqo::Vec3 *normals = nullptr;
	unsigned num_vertices = 0;
	unsigned num_texcoords = 0;
	unsigned num_indices = 0;
	unsigned num_normals = 0;
	bool isValid() const { return num_vertices > 0 && num_indices > 0; }
} Mesh;

class GameObject {
	public:
		void update(psyqo::Angle angle);
		void draw(psyqo::OrderingTable<> &ot);

		Mesh mesh;
		texture::Texture texture;

		psyqo::Vec3 position;
		psyqo::Vec3 rotation;
		psyqo::Vec3 scale = {1.0_fp, 1.0_fp, 1.0_fp};

		bool visible = true;
		bool active = true;

	private:

};

} // namespace game_object
