#pragma once
#include "../../pch.h"
#include "../../Types.h"

class Mesh
{
public:
	bool Load(ID3D11Device* device, const VERTEX* vertices, UINT vertexCount, const UINT* indices, UINT indexCount);
	void Draw(ID3D11DeviceContext* context) const;

private:
	Microsoft::WRL::ComPtr<ID3D11Buffer> m_pVBuffer;
	Microsoft::WRL::ComPtr<ID3D11Buffer> m_pIBuffer;
	UINT m_indexCount = 0;
};