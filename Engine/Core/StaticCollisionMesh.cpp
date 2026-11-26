#include "StaticCollisionMesh.h"
#include "../Component/MeshData.h"
#include <algorithm>
#include <cmath>

using namespace DirectX;

void StaticCollisionMesh::Build(const MeshData& mesh, FXMMATRIX world, float maxRadiusXZ, float maxHeight, float cellSize)
{
	m_tris.clear();
	m_cells.clear();
	m_cellSize = (std::max)(cellSize, 0.25f);
	m_dim = (int)std::ceil(2.0f * maxRadiusXZ / m_cellSize);
	m_originX = m_originZ = -maxRadiusXZ;
	m_cells.resize((size_t)m_dim * m_dim);

	std::vector<XMFLOAT3> worldPos(mesh.vertices.size());
	for (size_t i = 0; i < mesh.vertices.size(); ++i)
		XMStoreFloat3(&worldPos[i], XMVector3TransformCoord(XMLoadFloat3(&mesh.vertices[i].position), world));

	auto cellOf = [this](float v, float origin) { return std::clamp((int)std::floor((v - origin) / m_cellSize), 0, m_dim - 1); };
	for (size_t i = 0; i + 2 < mesh.indices.size(); i += 3)
	{
		const XMFLOAT3& a = worldPos[mesh.indices[i]];
		const XMFLOAT3& b = worldPos[mesh.indices[i + 1]];
		const XMFLOAT3& c = worldPos[mesh.indices[i + 2]];
		const bool outside = (std::max)({ a.x, b.x, c.x }) < -maxRadiusXZ || (std::min)({ a.x, b.x, c.x }) > maxRadiusXZ ||
			(std::max)({ a.z, b.z, c.z }) < -maxRadiusXZ || (std::min)({ a.z, b.z, c.z }) > maxRadiusXZ;
		if (outside || (std::min)({ a.y, b.y, c.y }) > maxHeight) continue;

		const XMFLOAT3 e1{ b.x - a.x, b.y - a.y, b.z - a.z }, e2{ c.x - a.x, c.y - a.y, c.z - a.z };
		const XMVECTOR cross = XMVector3Cross(XMLoadFloat3(&e1), XMLoadFloat3(&e2));
		const float area2 = XMVectorGetX(XMVector3Length(cross));
		if (area2 < 1e-8f) continue; // zero area (welded or sliver): no normal, nothing to hit (review 7 R5)
		XMFLOAT3 n;
		XMStoreFloat3(&n, cross / area2);
		const uint32_t id = (uint32_t)m_tris.size();
		m_tris.push_back({ a, e1, e2, n });
		const int x0 = cellOf((std::min)({ a.x, b.x, c.x }), m_originX), x1 = cellOf((std::max)({ a.x, b.x, c.x }), m_originX);
		const int z0 = cellOf((std::min)({ a.z, b.z, c.z }), m_originZ), z1 = cellOf((std::max)({ a.z, b.z, c.z }), m_originZ);
		for (int z = z0; z <= z1; ++z)
			for (int x = x0; x <= x1; ++x)
				m_cells[(size_t)z * m_dim + x].push_back(id);
	}
	m_stamp.assign(m_tris.size(), 0);
	m_query = 0;
}

bool StaticCollisionMesh::Raycast(const XMFLOAT3& from, const XMFLOAT3& to, float& hitFraction) const
{
	if (m_tris.empty()) return false;
	if (++m_query == 0) { std::fill(m_stamp.begin(), m_stamp.end(), 0u); m_query = 1; } // wrapped: clear old stamps

	const XMFLOAT3 d{ to.x - from.x, to.y - from.y, to.z - from.z };
	auto cellOf = [this](float v, float origin) { return std::clamp((int)std::floor((v - origin) / m_cellSize), 0, m_dim - 1); };
	// the camera arm is a few metres: the cells under the segment's box are only a handful
	const int x0 = cellOf((std::min)(from.x, to.x), m_originX), x1 = cellOf((std::max)(from.x, to.x), m_originX);
	const int z0 = cellOf((std::min)(from.z, to.z), m_originZ), z1 = cellOf((std::max)(from.z, to.z), m_originZ);

	float best = 1.0f;
	bool hit = false;
	for (int z = z0; z <= z1; ++z)
		for (int x = x0; x <= x1; ++x)
			for (uint32_t id : m_cells[(size_t)z * m_dim + x])
			{
				if (m_stamp[id] == m_query) continue;
				m_stamp[id] = m_query;
				const Tri& t = m_tris[id];
				// Moller-Trumbore ray / triangle (both sides): t along the segment, u v inside the triangle
				const XMFLOAT3 p{ d.y * t.edge2.z - d.z * t.edge2.y, d.z * t.edge2.x - d.x * t.edge2.z, d.x * t.edge2.y - d.y * t.edge2.x };
				const float det = t.edge1.x * p.x + t.edge1.y * p.y + t.edge1.z * p.z;
				if (std::fabs(det) < 1e-9f) continue; // parallel
				const float inv = 1.0f / det;
				const XMFLOAT3 s{ from.x - t.a.x, from.y - t.a.y, from.z - t.a.z };
				const float u = (s.x * p.x + s.y * p.y + s.z * p.z) * inv;
				if (u < 0.0f || u > 1.0f) continue;
				const XMFLOAT3 q{ s.y * t.edge1.z - s.z * t.edge1.y, s.z * t.edge1.x - s.x * t.edge1.z, s.x * t.edge1.y - s.y * t.edge1.x };
				const float v = (d.x * q.x + d.y * q.y + d.z * q.z) * inv;
				if (v < 0.0f || u + v > 1.0f) continue;
				const float f = (t.edge2.x * q.x + t.edge2.y * q.y + t.edge2.z * q.z) * inv;
				if (f >= 0.0f && f < best) { best = f; hit = true; }
			}
	if (hit) hitFraction = best;
	return hit;
}

namespace
{
	// closest point on triangle (a, a+e1, a+e2) to p: Ericson, Real-Time Collision Detection 5.1.5
	XMVECTOR ClosestOnTriangle(FXMVECTOR p, FXMVECTOR a, FXMVECTOR b, GXMVECTOR c)
	{
		const XMVECTOR ab = b - a, ac = c - a, ap = p - a;
		const float d1 = XMVectorGetX(XMVector3Dot(ab, ap)), d2 = XMVectorGetX(XMVector3Dot(ac, ap));
		if (d1 <= 0.0f && d2 <= 0.0f) return a;
		const XMVECTOR bp = p - b;
		const float d3 = XMVectorGetX(XMVector3Dot(ab, bp)), d4 = XMVectorGetX(XMVector3Dot(ac, bp));
		if (d3 >= 0.0f && d4 <= d3) return b;
		const float vc = d1 * d4 - d3 * d2;
		if (vc <= 0.0f && d1 >= 0.0f && d3 <= 0.0f) return a + ab * (d1 / (d1 - d3));
		const XMVECTOR cp = p - c;
		const float d5 = XMVectorGetX(XMVector3Dot(ab, cp)), d6 = XMVectorGetX(XMVector3Dot(ac, cp));
		if (d6 >= 0.0f && d5 <= d6) return c;
		const float vb = d5 * d2 - d1 * d6;
		if (vb <= 0.0f && d2 >= 0.0f && d6 <= 0.0f) return a + ac * (d2 / (d2 - d6));
		const float va = d3 * d6 - d5 * d4;
		if (va <= 0.0f && (d4 - d3) >= 0.0f && (d5 - d6) >= 0.0f) return b + (c - b) * ((d4 - d3) / ((d4 - d3) + (d5 - d6)));
		const float denom = 1.0f / (va + vb + vc);
		return a + ab * (vb * denom) + ac * (vc * denom);
	}
}

bool StaticCollisionMesh::PushOutSphere(XMFLOAT3& center, float radius, float maxUpNormal) const
{
	if (m_tris.empty() || radius <= 0.0f) return false;
	auto cellOf = [this](float v, float origin) { return std::clamp((int)std::floor((v - origin) / m_cellSize), 0, m_dim - 1); };
	bool moved = false;
	for (int pass = 0; pass < 3; ++pass) // a corner = two walls: a pass per wall settles it
	{
		if (++m_query == 0) { std::fill(m_stamp.begin(), m_stamp.end(), 0u); m_query = 1; }
		const XMVECTOR p = XMLoadFloat3(&center);
		XMVECTOR push = XMVectorZero();
		const int x0 = cellOf(center.x - radius, m_originX), x1 = cellOf(center.x + radius, m_originX);
		const int z0 = cellOf(center.z - radius, m_originZ), z1 = cellOf(center.z + radius, m_originZ);
		float deepest = 0.0f;
		for (int z = z0; z <= z1; ++z)
			for (int x = x0; x <= x1; ++x)
				for (uint32_t id : m_cells[(size_t)z * m_dim + x])
				{
					if (m_stamp[id] == m_query) continue;
					m_stamp[id] = m_query;
					const Tri& t = m_tris[id];
					const XMVECTOR a = XMLoadFloat3(&t.a), e1 = XMLoadFloat3(&t.edge1), e2 = XMLoadFloat3(&t.edge2);
					const XMVECTOR n = XMLoadFloat3(&t.normal);
					if (std::fabs(XMVectorGetY(n)) > maxUpNormal) continue; // floor / ceiling: not a wall
					const XMVECTOR q = ClosestOnTriangle(p, a, a + e1, a + e2);
					const XMVECTOR full = p - q;
					const float dist3 = XMVectorGetX(XMVector3Length(full));
					if (dist3 >= radius) continue; // not touching (in 3D: a ledge overhead doesn't push)
					// horizontal only: walls push sideways, never up. How far sideways until the sphere just touches:
					const float dy = XMVectorGetY(full);
					XMVECTOR away = XMVectorSetY(full, 0.0f);
					const float dist = XMVectorGetX(XMVector3Length(away));
					const float depth = sqrtf((std::max)(radius * radius - dy * dy, 0.0f)) - dist;
					if (depth <= 0.0f) continue;
					if (dist < 1e-5f) away = XMVectorSetY(n, 0.0f); // the centre is ON the face: use its normal
					if (XMVectorGetX(XMVector3LengthSq(away)) < 1e-10f) continue;
					if (depth > deepest) { deepest = depth; push = XMVector3Normalize(away) * depth; } // deepest first, the next pass the rest
				}
		if (deepest <= 0.0f) break;
		XMStoreFloat3(&center, p + push);
		moved = true;
	}
	return moved;
}
