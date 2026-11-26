#pragma once
#include "../pch.h"
#include "../Types.h"
#include "TextureCube.h"
#include "Material.h"

// Not a GameObject on purpose: it needs draw-order (drawn first) and depth-state
// behavior (no depth write, position follows camera without rotating) that don't
// fit the normal MeshRenderer/GameObject pipeline.
class Skybox
{
public:
	bool Init(ID3D11Device* device, const std::string faces[6]);
	void Draw(ID3D11DeviceContext* context);
	const TextureCube& GetCubemap() const { return m_cubemap; } // R05: lit shaders reflect it (t4)
private:
	Microsoft::WRL::ComPtr<ID3D11Buffer> m_vBuffer;
	Microsoft::WRL::ComPtr<ID3D11Buffer> m_iBuffer;
	Microsoft::WRL::ComPtr<ID3D11DepthStencilState> m_noWriteDepthState;
	UINT m_indexCount = 0;
	Material m_material;
	TextureCube m_cubemap;
};
