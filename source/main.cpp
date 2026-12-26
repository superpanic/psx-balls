#include "psyqo/application.hh"
#include "psyqo/cdrom-device.hh"
#include "psyqo/fixed-point.hh"
#include "psyqo/fragments.hh"
#include "psyqo/gpu.hh"
#include "psyqo/gte-kernels.hh"
#include "psyqo/gte-registers.hh"
#include "psyqo/primitives/common.hh"
#include "psyqo/primitives/triangles.hh"
#include "psyqo/primitives/lines.hh"
#include "psyqo/scene.hh"
#include "psyqo/soft-math.hh"
#include "psyqo/trigonometry.hh"
#include <psyqo/xprintf.h>
#include <EASTL/string.h>
#include "psyqo/font.hh"
#include "psyqo/simplepad.hh"
#include "level_buffer.hh"
#include "camera.hh"
#include "floor_grid.hh"

#include <cstddef>
#include <cstdint>

#include "gbl_parser.hh"
#include "cd.hh"
#include "texture.hh"

#define DEBUG_DRAW_EDGES
#define INCLUDE_EXTRA_SCENES
#define FLOOR_GRID
#define DEBUG_HEADS_UP

using namespace psyqo::fixed_point_literals;
using namespace psyqo::trig_literals;

static constexpr unsigned FOV = 80;
static constexpr unsigned ORDERING_TABLE_SIZE = 2048;
static constexpr unsigned MAX_TRIANGLES = 512;

static constexpr psyqo::Matrix33 identity = {{
	{1.0_fp, 0.0_fp, 0.0_fp},
	{0.0_fp, 1.0_fp, 0.0_fp},
	{0.0_fp, 0.0_fp, 1.0_fp},
}};

static CD cdrom;
static psyqo::SimplePad gamePad;


// global textures and meshes used in the game
static texture::Texture g_textures[2];
static game_object::Mesh g_meshes[8];

static LoadRequest g_load_model;
static LoadRequest g_load_texture;

static game_camera::Camera g_camera;

static game_object::GameObject g_object;

static floor_grid::Grid g_grid;

class Game final : public psyqo::Application {
	void prepare() override;
	void createScene() override;

	public:
		psyqo::Trig<> m_trig;
		psyqo::Font<> m_font;
};

class GameScene final : public psyqo::Scene {
	public:
		void start(StartReason reason) override;
		void frame() override;

		psyqo::Angle m_rotx = 0;
		psyqo::Angle m_roty = 0;
		psyqo::Angle m_rotz = 0;

		// We need to create 2 OrderingTable objects since we can't reuse a single one
		// for both framebuffers, as the previous one may not finish transfering in
		// time.
		psyqo::OrderingTable<ORDERING_TABLE_SIZE> m_ots[2];

		// Since we're using an ordering table, 
		// we need to sort fill commands,
		// otherwise they'll draw over everything.
		psyqo::Fragments::SimpleFragment<psyqo::Prim::FastFill> m_clear[2];
		// define an array of triangles used to draw the object
//		eastl::array<psyqo::Fragments::SimpleFragment<psyqo::Prim::TexturedTriangle>, MAX_TRIANGLES> m_triangles;
		eastl::array< psyqo::Fragments::SimpleFragment<psyqo::Prim::GouraudTexturedTriangle>, MAX_TRIANGLES > m_triangles[2];
		// background color for the clear command
		static constexpr psyqo::Color c_bg = {.r = 63, .g = 63, .b = 63};
		
		// object axis
		eastl::array<psyqo::Fragments::SimpleFragment<psyqo::Prim::Line>, 3> m_axis;
		static constexpr psyqo::Color c_ax = {.r = 255, .g = 0, .b = 0};

#ifdef DEBUG_DRAW_EDGES
		// define an array of line primitives to draw the object
		eastl::array<psyqo::Fragments::SimpleFragment<psyqo::Prim::Line>, MAX_TRIANGLES * 3> m_lines[2];
		
#endif

#ifdef FLOOR_GRID
		// define an array of line primitives to draw the floor grid
		eastl::array<psyqo::Fragments::SimpleFragment<psyqo::Prim::Line>, 5 * 2> m_floor_grid[2];
#endif // FLOOR_GRID

	private:
		psyqo::Matrix33 m_light_direction = {{
			{0.0_fp, -1.0_fp, 0.0_fp}, // light 1
			{0.0_fp, 0.0_fp, 0.0_fp}, // light 2
			{0.0_fp, 0.0_fp, 0.0_fp}, // light 3
		}};
		// light vertex colors (vertical)
		psyqo::Matrix33 m_light_color = {{
			{1.0_fp, 0.0_fp, 0.0_fp}, // R
			{1.0_fp, 0.0_fp, 0.0_fp}, // G
			{1.0_fp, 0.0_fp, 0.0_fp}, // B
		}};
		
		// line color
		static constexpr psyqo::Color c_li = {.r = 0, .g = 0, .b = 0};
		// mid grey
		static constexpr psyqo::Color m_color_grey = {.r = 128, .g = 128, .b = 128};
};

#ifdef INCLUDE_EXTRA_SCENES
	class LoadScene final : public psyqo::Scene {
		public:
			void start(StartReason reason) override;
			void frame() override;
			void teardown(TearDownReason reason) override;
	};

	class PauseScene final : public psyqo::Scene {
		public:
			void start(StartReason reason) override;
			void frame() override;
	};


#endif


static Game game;
static GameScene gameScene;
#ifdef INCLUDE_EXTRA_SCENES
 static LoadScene loadScene;
 static PauseScene pauseScene;
#endif

void Game::prepare() {
	psyqo::GPU::Configuration config;
	config.set(psyqo::GPU::Resolution::W320)
	    .set(psyqo::GPU::VideoMode::AUTO)
	    .set(psyqo::GPU::ColorMode::C15BITS)
	    .set(psyqo::GPU::Interlace::PROGRESSIVE);
	gpu().initialize(config);

}

void Game::createScene() { 
	m_font.uploadSystemFont(gpu());
	gamePad.initialize();
	pushScene(&loadScene);
}

#ifdef INCLUDE_EXTRA_SCENES
void LoadScene::start(StartReason reason) {
	printf("TitleScene started\n");

	g_load_model.setFilename("BALL.GLB;1");
	g_load_model.loaded_size = 0;
	g_load_model.callback = [this](bool success, uint32_t size) {
		if(success) {
			g_load_model.loaded_size = size;
			parse_GBL(cdrom.extractFile(), g_load_model.loaded_size, &g_object.mesh);
			printf("Buffer kB left: %d of %d\n", level_buffer::buffer_bytes_free()>>10, level_buffer::total_bytes()>>10);
			printf("Loaded model %d bytes\n", size);
		} else {
			printf("Failed to load file\n");
		}
	};
	cdrom.request(g_load_model);

	g_load_texture.setFilename("MILK.TIM;1");
	g_load_texture.loaded_size = 0;
	g_load_texture.callback = [this](bool success, uint32_t size) {
		if(success) {
			g_load_texture.loaded_size = size;
			parse_TIM(cdrom.extractFile(), g_load_texture.loaded_size, &g_object.texture);
			psyqo::Kernel::assert(g_object.texture.isValid(), "Failed to load texture from TIM file");
			printf("Buffer kB left: %d of %d\n", level_buffer::buffer_bytes_free()>>10, level_buffer::total_bytes()>>10);
			g_object.texture.tpage = texture::pack_TPage(g_object.texture.ix, g_object.texture.iy, g_object.texture.pmode);
			g_object.texture.enableDisplayArea();
			g_object.texture.clut_index = texture::pack_CLUT(g_object.texture.cx, g_object.texture.cy);
			gpu().uploadToVRAM(g_object.texture.pixel_bytes, {g_object.texture.ix, g_object.texture.iy, g_object.texture.iw, g_object.texture.ih});
			if(g_object.texture.has_clut) {
				gpu().uploadToVRAM(g_object.texture.clut_bytes, {g_object.texture.cx, g_object.texture.cy, g_object.texture.cw, g_object.texture.ch});
			}
			printf("Loaded texture %d bytes\n", size);
		} else {
			printf("Failed to load texture\n");
		}
	};
	cdrom.request(g_load_texture);
}

 void LoadScene::frame() {
	cdrom.advance();   // Drive the state machine

	gpu().clear({.r = 0, .g = 0, .b = 0} );
	if(g_object.mesh.isValid()) {
		auto pad = psyqo::SimplePad::Pad1;
		if(gamePad.isButtonPressed(pad, psyqo::SimplePad::Button::Cross)) {
			pushScene(&gameScene);
		}
		game.m_font.print(gpu(), "Press X to start!", {{.x = 10, .y = 10}}, {.r = 255, .g = 255, .b = 255});
	} else {
		game.m_font.print(gpu(), "Loading ...", {{.x = 10, .y = 10}}, {.r = 255, .g = 255, .b = 255});
	}
}

void LoadScene::teardown(TearDownReason reason) {
	printf("TitleScene torn down\n");
}

void PauseScene::start(StartReason reason) {}
void PauseScene::frame() {}

#endif

void GameScene::start(StartReason reason) {
	// clear the translation registers
	psyqo::GTE::clear<psyqo::GTE::Register::TRX, psyqo::GTE::Unsafe>();
	psyqo::GTE::clear<psyqo::GTE::Register::TRY, psyqo::GTE::Unsafe>();
	psyqo::GTE::clear<psyqo::GTE::Register::TRZ, psyqo::GTE::Unsafe>();

	// set the screen offset in the GTE. 
	// (this is half the X and Y resolutions as standard)
	psyqo::GTE::write<psyqo::GTE::Register::OFX, psyqo::GTE::Unsafe>(psyqo::FixedPoint<16>(160.0).raw());
	psyqo::GTE::write<psyqo::GTE::Register::OFY, psyqo::GTE::Unsafe>(psyqo::FixedPoint<16>(120.0).raw());

	// write the projection plane distance (FOV).
	psyqo::GTE::write<psyqo::GTE::Register::H, psyqo::GTE::Unsafe>(FOV);

	// set the scaling for Z averaging.
	psyqo::GTE::write<psyqo::GTE::Register::ZSF3, psyqo::GTE::Unsafe>(0x155); // otz compression for triangles
	psyqo::GTE::write<psyqo::GTE::Register::ZSF4, psyqo::GTE::Unsafe>(0x100); // otz compression for quads

	// set the light direction and color for the scene
	psyqo::GTE::writeUnsafe<psyqo::GTE::PseudoRegister::Light>(m_light_direction);
	psyqo::GTE::writeUnsafe<psyqo::GTE::PseudoRegister::Color>(m_light_color);

	constexpr int32_t ambient = 0x200;  // 0.125
	psyqo::GTE::write<psyqo::GTE::Register::RBK>(ambient);
	psyqo::GTE::write<psyqo::GTE::Register::GBK>(ambient);
	psyqo::GTE::write<psyqo::GTE::Register::BBK>(ambient);

	// set the base color for the scene
	psyqo::GTE::write<psyqo::GTE::Register::RGB>(m_color_grey.packed);

	// move the object slightly forward in the Z direction
	g_object.position.z = psyqo::FixedPoint<>(1.5);

	g_grid.position.z = psyqo::FixedPoint<>(1.5);
	floor_grid::scale(g_grid, {0.5_fp, 0.5_fp, 0.5_fp});

}

void GameScene::frame() {

	// indices of the vertices in the mesh
	static uint16_t ia, ib, ic;

	// light color for the triangle vertices
	static	psyqo::Color colorA, colorB, colorC;

	// transformed normals for the vertices
	static	psyqo::Vec3 transformedNormalA, transformedNormalB, transformedNormalC;

	
	auto pad = psyqo::SimplePad::Pad1;
	if(gamePad.isButtonPressed(pad, psyqo::SimplePad::Button::Left)) { // (press right arrow)
		//g_object.position.x -= psyqo::FixedPoint<>(0.01);
		g_camera.position.x -= psyqo::FixedPoint<>(0.01);
	}
	if(gamePad.isButtonPressed(pad, psyqo::SimplePad::Button::Right)) { // (press down arrow)
		//g_object.position.x += psyqo::FixedPoint<>(0.01);
		g_camera.position.x += psyqo::FixedPoint<>(0.01);
	}
	if(gamePad.isButtonPressed(pad, psyqo::SimplePad::Button::Up)) { // (press up arrow)
		g_camera.position.y += psyqo::FixedPoint<>(0.01);
//		m_rotx += psyqo::Angle(0.01); // rolls forward
	}
	if(gamePad.isButtonPressed(pad, psyqo::SimplePad::Button::Down)) { // (press left arrow)
//		m_rotx -= psyqo::Angle(0.01); // turns left
		g_camera.position.y -= psyqo::FixedPoint<>(0.01);
	}

	m_rotx += psyqo::Angle(0.01); // rolls forward
	m_roty += psyqo::Angle(0.01); // rolls sideways

	// get which frame we're currently drawing
	int parity = gpu().getParity();
	auto &ot = m_ots[parity];
	auto &clear = m_clear[parity];

	// chain the fill command accordingly to clear the buffer
	gpu().getNextClear(clear.primitive, c_bg);
	gpu().chain(clear);


	// camera: look at the object
	// game_camera::look_at(g_camera, g_object.position);

	// transform the object's position into camera space
	psyqo::Vec3 relativePosition = g_object.position - g_camera.position;
	// convert the relative position into camera space using the camera's orientation
	psyqo::Vec3 cameraSpacePosition;
	psyqo::SoftMath::matrixVecMul3(g_camera.orientation, relativePosition, &cameraSpacePosition);

	// add the camera space position to the GTE
	psyqo::GTE::writeUnsafe<psyqo::GTE::PseudoRegister::Translation>(cameraSpacePosition);


	// create a rotation matrix for the object
	auto transform = psyqo::SoftMath::generateRotationMatrix33(m_rotx, psyqo::SoftMath::Axis::X, game.m_trig);
	auto rotY = psyqo::SoftMath::generateRotationMatrix33(m_roty, psyqo::SoftMath::Axis::Y, game.m_trig);
	psyqo::SoftMath::multiplyMatrix33(transform, rotY, &transform);
	auto rotZ = psyqo::SoftMath::generateRotationMatrix33(m_rotz, psyqo::SoftMath::Axis::Z, game.m_trig);
	psyqo::SoftMath::multiplyMatrix33(transform, rotZ, &transform);

	// add the camera's orientation to the object's transform
	psyqo::SoftMath::multiplyMatrix33(g_camera.orientation, transform, &transform);

	// write the rotation matrix to the GTE
	psyqo::GTE::writeUnsafe<psyqo::GTE::PseudoRegister::Rotation>(transform);

	// holding the projected 2D results of the 3D vertices, 
	// which will be used to draw a polygon on screen
	eastl::array<psyqo::Vertex, 3> projected;


	// will only run if the mesh has any indices to process
	for(int i=0, t=0; i<g_object.mesh.num_indices; i+=3, t++) {

		// inverse order
		ia = g_object.mesh.indices[i+2];
		ib = g_object.mesh.indices[i+1];
		ic = g_object.mesh.indices[i+0];


		// LIGHT CALCULATION
		// load the normal of vertex A into the GTE
		psyqo::GTE::writeUnsafe<psyqo::GTE::PseudoRegister::V0>(g_object.mesh.normals[ia]);
		psyqo::GTE::Kernels::rtv0();
		psyqo::GTE::read<psyqo::GTE::Register::IR1>((uint32_t*)&transformedNormalA.x);
		psyqo::GTE::read<psyqo::GTE::Register::IR2>((uint32_t*)&transformedNormalA.y);
		psyqo::GTE::read<psyqo::GTE::Register::IR3>((uint32_t*)&transformedNormalA.z);

		// load the normal of vertex B into the GTE
		psyqo::GTE::writeUnsafe<psyqo::GTE::PseudoRegister::V1>(g_object.mesh.normals[ib]);
		psyqo::GTE::Kernels::rtv1();
		psyqo::GTE::read<psyqo::GTE::Register::IR1>((uint32_t*)&transformedNormalB.x);
		psyqo::GTE::read<psyqo::GTE::Register::IR2>((uint32_t*)&transformedNormalB.y);
		psyqo::GTE::read<psyqo::GTE::Register::IR3>((uint32_t*)&transformedNormalB.z);
		
		// load the normal of vertex C into the GTE
		psyqo::GTE::writeUnsafe<psyqo::GTE::PseudoRegister::V2>(g_object.mesh.normals[ic]);
		psyqo::GTE::Kernels::rtv2();
		psyqo::GTE::read<psyqo::GTE::Register::IR1>((uint32_t*)&transformedNormalC.x);
		psyqo::GTE::read<psyqo::GTE::Register::IR2>((uint32_t*)&transformedNormalC.y);
		psyqo::GTE::read<psyqo::GTE::Register::IR3>((uint32_t*)&transformedNormalC.z);
		
		// transformed normals are now available in the GTE's V0, V1, and V2 registers
		psyqo::GTE::writeUnsafe<psyqo::GTE::PseudoRegister::V0>(transformedNormalA);
		psyqo::GTE::writeUnsafe<psyqo::GTE::PseudoRegister::V1>(transformedNormalB);
		psyqo::GTE::writeUnsafe<psyqo::GTE::PseudoRegister::V2>(transformedNormalC);

		// normal color calculation for textured primitive vertices
		psyqo::GTE::Kernels::ncct();

		psyqo::GTE::read<psyqo::GTE::Register::RGB0>(&colorA.packed);
		psyqo::GTE::read<psyqo::GTE::Register::RGB1>(&colorB.packed);
		psyqo::GTE::read<psyqo::GTE::Register::RGB2>(&colorC.packed);


		// VERTEX TRANSFORMATION
		// load vertices into the GTE
		psyqo::GTE::writeUnsafe<psyqo::GTE::PseudoRegister::V0>(g_object.mesh.vertices[ia]); // count backwards because the GTE expects them in reverse order
		psyqo::GTE::writeUnsafe<psyqo::GTE::PseudoRegister::V1>(g_object.mesh.vertices[ib]);
		psyqo::GTE::writeUnsafe<psyqo::GTE::PseudoRegister::V2>(g_object.mesh.vertices[ic]);

		// perform rtpt (perspective transformation) to the three verticies
		psyqo::GTE::Kernels::rtpt();

		// nclip determines the winding of the vertices, used to check which direction the face is pointing. Clockwise winding means the face is oriented towards us.
		psyqo::GTE::Kernels::nclip();

		// read the result of nclip and skip rendering this face if it's not facing us
		int32_t mac0 = 0;
		psyqo::GTE::read<psyqo::GTE::Register::MAC0>(reinterpret_cast<uint32_t*>(&mac0));
		if(mac0 <= 0) continue;

		// average depth of the triangle for ordering table
		psyqo::GTE::Kernels::avsz3();
		int32_t zIndex = 0;
		psyqo::GTE::read<psyqo::GTE::Register::OTZ>(reinterpret_cast<uint32_t*>(&zIndex));
 		if(zIndex < 0 || zIndex >= ORDERING_TABLE_SIZE) continue;

		psyqo::GTE::read<psyqo::GTE::Register::SXY0>(&projected[0].packed);
		psyqo::GTE::read<psyqo::GTE::Register::SXY1>(&projected[1].packed);
		psyqo::GTE::read<psyqo::GTE::Register::SXY2>(&projected[2].packed);

		psyqo::Kernel::assert(t < m_triangles[parity].size(), "triangle index out of bounds");
		auto &tri = m_triangles[parity][t];
		tri.primitive.pointA = projected[0];
		tri.primitive.pointB = projected[1];
		tri.primitive.pointC = projected[2];

		if(g_object.texture.isValid()) {
			// texture
			tri.primitive.uvA = toUVCoords(g_object.mesh.texcoords[ia].x, g_object.mesh.texcoords[ia].y, g_object.texture);
			tri.primitive.uvB = toUVCoords(g_object.mesh.texcoords[ib].x, g_object.mesh.texcoords[ib].y, g_object.texture);
			auto          uvC = toUVCoords(g_object.mesh.texcoords[ic].x, g_object.mesh.texcoords[ic].y, g_object.texture);
			tri.primitive.uvC = { uvC.u, uvC.v, 0 }; // uvC needs padding to 32 bits
		
			tri.primitive.clutIndex = psyqo::PrimPieces::ClutIndex(g_object.texture.cx >> 4, g_object.texture.cy);
			psyqo::Kernel::assert(g_object.texture.pmode <= 3, "Invalid pixel mode");
			auto colorMode = static_cast<psyqo::Prim::TPageAttr::ColorMode>(g_object.texture.pmode);
			tri.primitive.tpage.setPageX(g_object.texture.ix >> 6)
					.setPageY(g_object.texture.iy >> 8)
					.set(colorMode);
		}

		// color values are packed into 32-bit integers
		tri.primitive.setColorA(colorA);
		tri.primitive.setColorB(colorB);
		tri.primitive.setColorC(colorC);

		tri.primitive.setOpaque();

		ot.insert(tri, zIndex);

		// draw object axis (for debugging)
		
#ifdef DEBUG_DRAW_EDGES
		// draw the edges of the triangle as lines
		auto &lin0 = m_lines[parity][i];
		lin0.primitive.pointA.x = projected[0].x;
		lin0.primitive.pointA.y = projected[0].y;
		lin0.primitive.pointB.x = projected[1].x;
		lin0.primitive.pointB.y = projected[1].y;
		lin0.primitive.setColor(c_li); // black lines
		ot.insert(lin0, 0); // zIndex of 0, always be drawn on top!

		auto &lin1 = m_lines[parity][i+1];
		lin1.primitive.pointA.x = projected[1].x;
		lin1.primitive.pointA.y = projected[1].y;
		lin1.primitive.pointB.x = projected[2].x;
		lin1.primitive.pointB.y = projected[2].y;
		lin1.primitive.setColor(c_li);
		ot.insert(lin1, 0);

		auto &lin2 = m_lines[parity][i+2];
		lin2.primitive.pointA.x = projected[2].x;
		lin2.primitive.pointA.y = projected[2].y;
		lin2.primitive.pointB.x = projected[0].x;
		lin2.primitive.pointB.y = projected[0].y;
		lin2.primitive.setColor(c_li);

		ot.insert(lin2, 0);
#endif // DEBUG_DRAW_EDGES

	}

#ifdef FLOOR_GRID
	psyqo::Vec3 gridVertexA;
	psyqo::Vec3 gridVertexB;
	//static constexpr psyqo::FixedPoint<> offset = psyqo::FixedPoint<>(1.5);

	// camera is already set up
	relativePosition = g_grid.position - g_camera.position;
	psyqo::SoftMath::matrixVecMul3(g_camera.orientation, relativePosition, &cameraSpacePosition);
	psyqo::GTE::writeUnsafe<psyqo::GTE::PseudoRegister::Translation>(cameraSpacePosition);

	transform = psyqo::SoftMath::generateRotationMatrix33(g_grid.x_rot, psyqo::SoftMath::Axis::X, game.m_trig);
	rotY = psyqo::SoftMath::generateRotationMatrix33(g_grid.y_rot, psyqo::SoftMath::Axis::Y, game.m_trig);
	psyqo::SoftMath::multiplyMatrix33(transform, rotY, &transform);
	rotZ = psyqo::SoftMath::generateRotationMatrix33(g_grid.z_rot, psyqo::SoftMath::Axis::Z, game.m_trig);
	psyqo::SoftMath::multiplyMatrix33(transform, rotZ, &transform);

	psyqo::SoftMath::multiplyMatrix33(g_camera.orientation, transform, &transform);

	// write the rotation matrix to the GTE
	psyqo::GTE::writeUnsafe<psyqo::GTE::PseudoRegister::Rotation>(transform);

	for (int i = 0; i < g_grid.vertices.size(); i++) {
		// load grid vertices into the GTE
		gridVertexA.x = g_grid.vertices[i].x + g_grid.position.x;
		gridVertexA.y = g_grid.position.y;
		gridVertexA.z = g_grid.vertices[i].z + g_grid.position.z;

		i++;
		gridVertexB.x = g_grid.vertices[i].x + g_grid.position.x;
		gridVertexB.y = g_grid.position.y;
		gridVertexB.z = g_grid.vertices[i].z + g_grid.position.z;

		psyqo::GTE::writeUnsafe<psyqo::GTE::PseudoRegister::V0>(gridVertexA);
		psyqo::GTE::writeUnsafe<psyqo::GTE::PseudoRegister::V1>(gridVertexB);
		psyqo::GTE::Kernels::rtpt();

		// read the projected screen coordinates from the GTE
		psyqo::GTE::read<psyqo::GTE::Register::SXY0>(&projected[0].packed);
		psyqo::GTE::read<psyqo::GTE::Register::SXY1>(&projected[1].packed);

		// draw the line representing the grid segment
		auto &lin = m_floor_grid[parity][i/2];
		lin.primitive.pointA.x = projected[0].x;
		lin.primitive.pointA.y = projected[0].y;
		lin.primitive.pointB.x = projected[1].x;
		lin.primitive.pointB.y = projected[1].y;
		lin.primitive.setColor(c_li);
		ot.insert(lin, 0);
	}
#endif // FLOOR_GRID

#ifdef DEBUG_HEADS_UP
	char sbuffer[128] = {0};
	sprintf(sbuffer, "CAMERA POS: X:%d Y:%d Z:%d", g_camera.position.x.raw(), g_camera.position.y.raw(), g_camera.position.z.raw());
	game.m_font.print(gpu(), sbuffer, {{.x = 10, .y = 10}}, {.r = 255, .g = 255, .b = 0});
#endif // DEBUG_HEADS_UP

	gpu().chain(ot);
}

int main() { 
	return game.run(); 
}
