#pragma once
#include "../pch.h"
#include <DirectXMath.h>
#include <vector>
#include <cstdint>

struct MeshData;

class StaticCollisionMesh
{
public:
	void Build(const MeshData& mesh, DirectX::FXMMATRIX world, float maxRadiusXZ, float maxHeight, float cellSize);
	bool Raycast(const DirectX::XMFLOAT3& from, const DirectX::XMFLOAT3& to, float& hitFraction) const;
	struct Cylinder
	{
		float radius;
		float bottom;
		float top;
		float skin;
		int maxSlides;
	};
	bool MoveCylinder(DirectX::XMFLOAT3& feet, const DirectX::XMFLOAT3& wanted, const Cylinder& body) const;
	int TriangleCount() const { return (int)m_tris.size(); }
	bool Empty() const { return m_tris.empty(); }

private:
	struct Tri { DirectX::XMFLOAT3 a, edge1, edge2, normal; };
	struct BandEdge { DirectX::XMFLOAT2 a, b, normal; };
	struct Band
	{
		float lo = 0.0f, hi = 0.0f;
		std::vector<BandEdge> edges;
		std::vector<uint32_t> firstEdge;
		std::vector<std::vector<uint32_t>> cells;
	};
	const Band& BandFor(float lo, float hi) const;
	void GatherBand(const Band& band, float minX, float maxX, float minZ, float maxZ) const;
	float CentreReach(DirectX::XMFLOAT2 p, DirectX::XMFLOAT2 d) const;
	bool PushOutCircle(DirectX::XMFLOAT2& p, float radius, float skin) const;
	bool SweepCircle(DirectX::XMFLOAT2 p, DirectX::XMFLOAT2 d, float radius, float& t, DirectX::XMFLOAT2& normal) const;
	std::vector<Tri> m_tris;
	std::vector<std::vector<uint32_t>> m_cells;
	float m_cellSize = 2.0f;
	float m_originX = 0.0f, m_originZ = 0.0f;
	int m_dim = 0;
	mutable std::vector<uint32_t> m_stamp;
	mutable uint32_t m_query = 0;
	mutable std::vector<BandEdge> m_band;
	mutable std::vector<Band> m_bands;
};
