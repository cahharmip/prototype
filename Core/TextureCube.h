#pragma once
#include "../../pch.h"

class TextureCube
{
public:
	bool Load(ID3D11Device* device, const std::string faces[6]); // order: px, nx, py, ny, pz, nz
	void Bind(ID3D11DeviceContext* context, UINT slot = 0) const;
private:
	Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_srv;
	Microsoft::WRL::ComPtr<ID3D11SamplerState> m_sampler;
};
