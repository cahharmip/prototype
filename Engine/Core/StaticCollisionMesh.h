#pragma once
#include "../pch.h"
#include <DirectXMath.h>
#include <vector>
#include <cstdint>

struct MeshData;

// R11 static collision mesh (静的コリジョンメッシュ + 一様グリッド / uniform grid broad phase): the render mesh's
// triangles in world space, bucketed into a grid on the ground plane, so a short ray only tests the triangles in
// the few cells it crosses. Users: the camera's spring arm (Raycast), the fighters' bodies (MoveCylinder, S9a).
// Built once (the arena is static); rebuild after moving the mesh.
class StaticCollisionMesh
{
public:
	// keeps the triangles whose ground-plane box overlaps the square +-maxRadiusXZ round the origin and that start
	// below `maxHeight`: the fight area, not the whole 170 m colosseum (R11b: a box test, so a big floor or wall slab
	// with every corner outside is still kept)
	void Build(const MeshData& mesh, DirectX::FXMMATRIX world, float maxRadiusXZ, float maxHeight, float cellSize);
	// nearest hit on the segment from -> to; hitFraction = 0..1 along it. Both triangle sides count.
	bool Raycast(const DirectX::XMFLOAT3& from, const DirectX::XMFLOAT3& to, float& hitFraction) const;
	// S9a move-and-slide (連続衝突判定 / continuous collision) for an upright cylinder moving sideways, e.g. a
	// character's body: the swept circle stops at the first geometry inside the body's height band and the rest of
	// the step slides along it, so a step of any length (a dodge, a leap, a knockback) can't cross a wall in one tick.
	// Geometry wholly under `bottom` (the floor, a low step) or over `top` (an arch) doesn't block.
	struct Cylinder
	{
		float radius = 0.5f; // m
		float bottom = 0.3f; // m above the feet
		float top = 1.8f;    // m above the feet
		float skin = 0.01f;  // m left between the body and the geometry it stops at, so the next sweep starts outside it
		int maxSlides = 3;   // a corner is two walls: a slide per wall, what is left after the last one is dropped
	};
	// moves `feet` toward `wanted` on the ground plane (the height is wanted.y). false = nothing in the way and
	// feet == wanted exactly; true = the geometry stopped, turned or (it started inside) pushed it out.
	bool MoveCylinder(DirectX::XMFLOAT3& feet, const DirectX::XMFLOAT3& wanted, const Cylinder& body) const;
	int TriangleCount() const { return (int)m_tris.size(); }
	bool Empty() const { return m_tris.empty(); }

private:
	struct Tri { DirectX::XMFLOAT3 a, edge1, edge2, normal; }; // corner + two edges (Moller-Trumbore) + unit normal
	// a triangle cut to a cylinder's height band, seen from above: its outline edges on the ground plane (x, z)
	struct BandEdge { DirectX::XMFLOAT2 a, b, normal; }; // normal: the triangle's, flattened (0 if it faces up)
	void GatherBand(float minX, float maxX, float minZ, float maxZ, float lo, float hi) const;
	bool PushOutCircle(DirectX::XMFLOAT2& p, float radius) const;
	bool SweepCircle(DirectX::XMFLOAT2 p, DirectX::XMFLOAT2 d, float radius, float& t, DirectX::XMFLOAT2& normal) const;
	std::vector<Tri> m_tris;
	std::vector<std::vector<uint32_t>> m_cells; // per grid cell: the triangles touching it
	float m_cellSize = 2.0f;
	float m_originX = 0.0f, m_originZ = 0.0f;   // the grid's minimum corner
	int m_dim = 0;                              // cells per side
	// a triangle sits in several cells: stamp it per query so it is tested once
	mutable std::vector<uint32_t> m_stamp;
	mutable uint32_t m_query = 0;
	mutable std::vector<BandEdge> m_band; // the edges one MoveCylinder call tests (kept: no allocation per call)
};
