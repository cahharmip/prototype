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
	m_bands.clear(); // the outlines were cut from the old triangles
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
	// S9a numbers that are geometry tolerances, not tuning: lengths / areas below these are "zero"
	constexpr float kNoLength = 1e-12f;  // m or m^2: a zero-length step, edge or contact vector
	constexpr float kContactLength = 1e-6f; // m: a contact vector shorter than this has no direction
	constexpr float kOnEdge = 1e-5f;     // m: a centre this close to an edge is ON it (no direction to push along)
	constexpr float kFlatNormal = 1e-4f; // a triangle normal with less than this sideways faces straight up / down
	constexpr float kParallel = 1e-9f;   // cross product under which a path and an edge count as parallel
	constexpr int kPushOutPasses = 4;    // deepest overlap first; a corner needs one pass per wall, +2 spare
	constexpr size_t kMaxBands = 8;      // cached height bands; the fight uses 2 (player, enemy), sliders add more

	// one side of Sutherland-Hodgman: keeps the part of polygon `in` above (or below) the height y
	int ClipAtHeight(const XMFLOAT3* in, int count, float y, bool keepAbove, XMFLOAT3* out)
	{
		int kept = 0;
		for (int i = 0; i < count; ++i)
		{
			const XMFLOAT3& a = in[i];
			const XMFLOAT3& b = in[(i + 1) % count];
			const bool inA = keepAbove ? a.y >= y : a.y <= y;
			const bool inB = keepAbove ? b.y >= y : b.y <= y;
			if (inA) out[kept++] = a;
			if (inA != inB)
			{
				const float t = (y - a.y) / (b.y - a.y);
				out[kept++] = { a.x + (b.x - a.x) * t, y, a.z + (b.z - a.z) * t };
			}
		}
		return kept;
	}

	XMFLOAT2 ClosestOnSegment(XMFLOAT2 p, XMFLOAT2 a, XMFLOAT2 b)
	{
		const float abx = b.x - a.x, aby = b.y - a.y;
		const float len2 = abx * abx + aby * aby;
		const float t = len2 > kNoLength ? std::clamp(((p.x - a.x) * abx + (p.y - a.y) * aby) / len2, 0.0f, 1.0f) : 0.0f;
		return { a.x + abx * t, a.y + aby * t };
	}
}

// every triangle cut to lo..hi and seen from above, once per band: clipping is the expensive part of a move, and a
// fighter's band only changes when its tuning (or its height above the floor) does
const StaticCollisionMesh::Band& StaticCollisionMesh::BandFor(float lo, float hi) const
{
	for (const Band& band : m_bands)
		if (band.lo == lo && band.hi == hi) return band;
	if (m_bands.size() >= kMaxBands) m_bands.erase(m_bands.begin()); // the oldest (a slider dragged past it)
	Band& band = m_bands.emplace_back();
	band.lo = lo;
	band.hi = hi;
	band.firstEdge.resize(m_tris.size() + 1);
	for (size_t id = 0; id < m_tris.size(); ++id)
	{
		band.firstEdge[id] = (uint32_t)band.edges.size();
		const Tri& t = m_tris[id];
		const XMFLOAT3 tri[3] = { t.a, { t.a.x + t.edge1.x, t.a.y + t.edge1.y, t.a.z + t.edge1.z },
			{ t.a.x + t.edge2.x, t.a.y + t.edge2.y, t.a.z + t.edge2.z } };
		if ((std::max)({ tri[0].y, tri[1].y, tri[2].y }) < lo || (std::min)({ tri[0].y, tri[1].y, tri[2].y }) > hi) continue;
		XMFLOAT3 above[4], cut[5]; // a triangle cut by two planes has at most 5 corners
		const int countAbove = ClipAtHeight(tri, 3, lo, true, above);
		const int count = countAbove > 0 ? ClipAtHeight(above, countAbove, hi, false, cut) : 0;
		const float flat = sqrtf(t.normal.x * t.normal.x + t.normal.z * t.normal.z);
		const XMFLOAT2 normal = flat > kFlatNormal ? XMFLOAT2{ t.normal.x / flat, t.normal.z / flat } : XMFLOAT2{ 0.0f, 0.0f };
		for (int i = 0; i < count; ++i)
		{
			const XMFLOAT3& a = cut[i];
			const XMFLOAT3& b = cut[(i + 1) % count];
			band.edges.push_back({ { a.x, a.z }, { b.x, b.z }, normal });
		}
	}
	band.firstEdge[m_tris.size()] = (uint32_t)band.edges.size();
	// the grid again with only the triangles that have an outline in this band, in the same order, so a move tests
	// the same edges in the same order as clipping on the fly did (same floats, same result)
	band.cells.resize(m_cells.size());
	for (size_t c = 0; c < m_cells.size(); ++c)
		for (uint32_t id : m_cells[c])
			if (band.firstEdge[id + 1] > band.firstEdge[id]) band.cells[c].push_back(id);
	return band;
}

// the band's edges of the triangles in the cells under the box, into m_band
void StaticCollisionMesh::GatherBand(const Band& band, float minX, float maxX, float minZ, float maxZ) const
{
	m_band.clear();
	if (++m_query == 0) { std::fill(m_stamp.begin(), m_stamp.end(), 0u); m_query = 1; }
	auto cellOf = [this](float v, float origin) { return std::clamp((int)std::floor((v - origin) / m_cellSize), 0, m_dim - 1); };
	const int x0 = cellOf(minX, m_originX), x1 = cellOf(maxX, m_originX);
	const int z0 = cellOf(minZ, m_originZ), z1 = cellOf(maxZ, m_originZ);
	for (int z = z0; z <= z1; ++z)
		for (int x = x0; x <= x1; ++x)
			for (uint32_t id : band.cells[(size_t)z * m_dim + x])
			{
				if (m_stamp[id] == m_query) continue;
				m_stamp[id] = m_query;
				m_band.insert(m_band.end(), band.edges.begin() + band.firstEdge[id], band.edges.begin() + band.firstEdge[id + 1]);
			}
}

// how far (0..1) the centre gets along d before its path crosses an edge (1 = it doesn't). A push-out can be long
// and is not swept, so this keeps it from carrying the centre through a thin wall to its far side.
float StaticCollisionMesh::CentreReach(XMFLOAT2 p, XMFLOAT2 d) const
{
	float first = 1.0f;
	for (const BandEdge& e : m_band)
	{
		const float abx = e.b.x - e.a.x, abz = e.b.y - e.a.y;
		const float denom = d.x * abz - d.y * abx;
		if (std::fabs(denom) < kParallel) continue;
		const float apx = e.a.x - p.x, apz = e.a.y - p.y;
		const float t = (apx * abz - apz * abx) / denom; // along the path
		const float u = (apx * d.y - apz * d.x) / denom; // along the edge
		if (t >= 0.0f && t < first && u >= 0.0f && u <= 1.0f) first = t;
	}
	return first;
}

// a circle that overlaps an edge is pushed straight out of it, deepest first (a corner needs a pass per wall), but
// never across an edge: it stops a skin short of the first one on the way. If that leaves it overlapping, the sweep
// still stops every step further into the geometry, so it can only leave the way it came in.
bool StaticCollisionMesh::PushOutCircle(XMFLOAT2& p, float radius, float skin) const
{
	bool moved = false;
	for (int pass = 0; pass < kPushOutPasses; ++pass)
	{
		float deepest = 0.0f;
		XMFLOAT2 push{ 0.0f, 0.0f };
		for (const BandEdge& e : m_band)
		{
			const XMFLOAT2 q = ClosestOnSegment(p, e.a, e.b);
			const float dx = p.x - q.x, dz = p.y - q.y;
			const float dist = sqrtf(dx * dx + dz * dz);
			const float depth = radius - dist;
			if (depth <= deepest) continue;
			if (dist > kOnEdge) push = { dx / dist * depth, dz / dist * depth };
			else if (e.normal.x != 0.0f || e.normal.y != 0.0f) push = { e.normal.x * depth, e.normal.y * depth }; // centre ON the edge
			else continue;
			deepest = depth;
		}
		if (deepest <= 0.0f) break;
		const float reach = CentreReach(p, push);
		const float share = reach >= 1.0f ? 1.0f : (std::max)(0.0f, reach - skin / deepest);
		if (share <= 0.0f) break; // an edge right in the way: stay (overlapping) rather than cross it
		p.x += push.x * share;
		p.y += push.y * share;
		moved = true;
		if (share < 1.0f) break; // stopped short of an edge: another pass would only push at it again
	}
	return moved;
}

// the first moment (t = 0..1 along d) the moving circle touches an edge, and the way out of it at that moment.
// The circle against a segment = a point against the segment grown by the radius: two lines and two round ends.
bool StaticCollisionMesh::SweepCircle(XMFLOAT2 p, XMFLOAT2 d, float radius, float& t, XMFLOAT2& normal) const
{
	float best = 1.0f;
	bool hit = false;
	const float dd = d.x * d.x + d.y * d.y;
	if (dd < kNoLength) return false;
	auto roundEnd = [&](XMFLOAT2 c)
	{
		const float mx = p.x - c.x, mz = p.y - c.y;
		const float b = mx * d.x + mz * d.y;
		if (b >= 0.0f) return; // moving away from it
		const float c2 = mx * mx + mz * mz - radius * radius;
		float at = 0.0f;
		if (c2 > 0.0f)
		{
			const float disc = b * b - dd * c2;
			if (disc < 0.0f) return;
			at = (-b - sqrtf(disc)) / dd;
		}
		if (at > best) return;
		const float hx = mx + d.x * at, hz = mz + d.y * at;
		const float len = sqrtf(hx * hx + hz * hz);
		if (len < kContactLength) return;
		best = at; hit = true; normal = { hx / len, hz / len };
	};
	for (const BandEdge& e : m_band)
	{
		const float abx = e.b.x - e.a.x, abz = e.b.y - e.a.y;
		const float len2 = abx * abx + abz * abz;
		if (len2 > kNoLength)
		{
			const float len = sqrtf(len2);
			XMFLOAT2 n{ -abz / len, abx / len };
			float side = (p.x - e.a.x) * n.x + (p.y - e.a.y) * n.y;
			if (side < 0.0f) { n = { -n.x, -n.y }; side = -side; } // the side the circle is on
			const float toward = d.x * n.x + d.y * n.y;
			if (toward < 0.0f)
			{
				const float at = (std::max)(0.0f, (side - radius) / -toward);
				if (at <= best)
				{
					const float qx = p.x + d.x * at - e.a.x, qz = p.y + d.y * at - e.a.y;
					const float u = (qx * abx + qz * abz) / len2;
					if (u >= 0.0f && u <= 1.0f) { best = at; hit = true; normal = n; }
				}
			}
		}
		roundEnd(e.a);
		roundEnd(e.b);
	}
	if (hit) t = best;
	return hit;
}

bool StaticCollisionMesh::MoveCylinder(XMFLOAT3& feet, const XMFLOAT3& wanted, const Cylinder& body) const
{
	const float r = body.radius;
	if (m_tris.empty() || r <= 0.0f) { feet = wanted; return false; }
	const Band& band = BandFor(wanted.y + body.bottom, wanted.y + body.top);
	// every edge the body can touch anywhere along the step, and along a slide (it can turn out of the step's box)
	const float reach = r + body.skin + sqrtf((wanted.x - feet.x) * (wanted.x - feet.x) + (wanted.z - feet.z) * (wanted.z - feet.z));
	GatherBand(band, (std::min)(feet.x, wanted.x) - reach, (std::max)(feet.x, wanted.x) + reach,
		(std::min)(feet.z, wanted.z) - reach, (std::max)(feet.z, wanted.z) + reach);
	if (m_band.empty()) { feet = wanted; return false; }

	XMFLOAT2 p{ feet.x, feet.z };
	// a body that starts inside (a spawn spot, a radius just made bigger in the panel) is put out before it moves
	bool changed = PushOutCircle(p, r, body.skin);
	XMFLOAT2 d{ wanted.x - p.x, wanted.z - p.y };
	for (int slide = 0; slide <= body.maxSlides; ++slide)
	{
		float t = 1.0f;
		XMFLOAT2 n{};
		if (!SweepCircle(p, d, r, t, n)) { p.x += d.x; p.y += d.y; break; } // the rest of the step is free
		changed = true;
		// stop at the contact, then a skin off the surface along its normal (not back along the step: a shallow
		// angle would leave almost no gap and the next sweep would start touching)
		p.x += d.x * t + n.x * body.skin;
		p.y += d.y * t + n.y * body.skin;
		const XMFLOAT2 rest{ d.x * (1.0f - t), d.y * (1.0f - t) };
		const float into = rest.x * n.x + rest.y * n.y;
		d = { rest.x - n.x * into, rest.y - n.y * into }; // slide: only the part along the surface is left
	}
	if (!changed) { feet = wanted; return false; } // bit-exact with no collision: the same position as a plain add
	feet = { p.x, wanted.y, p.y };
	return true;
}
