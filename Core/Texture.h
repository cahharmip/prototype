#pragma once
#include "../../pch.h"

class Texture
{
public:
	bool Load(ID3D11Device* device, const std::wstring& filepath);
	void Bind(ID3D11DeviceContext* context, UINT slot = 0) const;
private:
	Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_srv;
	Microsoft::WRL::ComPtr<ID3D11SamplerState> m_sampler;
};