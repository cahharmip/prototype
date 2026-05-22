#pragma once
#include "../../pch.h"
#include "../../Types.h"
#include "Component.h"

class Mesh : public Component
{
public:
	void SetGeometry(const VERTEX* vertices, UINT vertexCount, const UINT* indices, UINT indexCount);
	void Init(ID3D11Device* device);
	void Draw(ID3D11DeviceContext* context) const;

private:
	std::vector<VERTEX> m_vertices;
	std::vector<UINT> m_indices;

	Microsoft::WRL::ComPtr<ID3D11Buffer> m_pVBuffer;
	Microsoft::WRL::ComPtr<ID3D11Buffer> m_pIBuffer;
};