#pragma once
#include "../pch.h"
#include <DirectXMath.h>
#include <vector>
#include <cstdint>

struct MeshData;

// R11 static collision mesh (静的コリジョンメッシュ + 一様グリッド / uniform grid broad phase): the render mesh's
// triangles in world space, bucketed into a grid on the ground plane, so a short ray only tests the triangles in
// the few cells it crosses. First user: the camera's spring arm. Later: line-of-sight and wall checks (F01, F02).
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
	// R11b sphere push-out (押し出し / depenetration, horizontal only): moves `center` on the ground plane until the
	// sphere no longer overlaps a wall. Faces whose normal points mostly up (the floor, ramps) don't push.
	// Returns true if it moved. Used to keep the fighters inside the arena (and so the camera arm's root).
	bool PushOutSphere(DirectX::XMFLOAT3& center, float radius, float maxUpNormal = 0.7f) const;
	int TriangleCount() const { return (int)m_tris.size(); }
	bool Empty() const { return m_tris.empty(); }

private:
	struct Tri { DirectX::XMFLOAT3 a, edge1, edge2, normal; }; // corner + two edges (Moller-Trumbore) + unit normal (push)
	std::vector<Tri> m_tris;
	std::vector<std::vector<uint32_t>> m_cells; // per grid cell: the triangles touching it
	float m_cellSize = 2.0f;
	float m_originX = 0.0f, m_originZ = 0.0f;   // the grid's minimum corner
	int m_dim = 0;                              // cells per side
	// a triangle sits in several cells: stamp it per query so it is tested once
	mutable std::vector<uint32_t> m_stamp;
	mutable uint32_t m_query = 0;
};
