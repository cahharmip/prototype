#pragma once
#include "../../pch.h"

class Texture
{
public:
	bool Load(ID3D11Device* device, const std::wstring& filepath);
	bool LoadFromMemory(ID3D11Device* device, const unsigned char* data, int size);
	void Bind(ID3D11DeviceContext* context, UINT slot = 0) const;
private:
	bool UploadPixels(ID3D11Device* device, const unsigned char* pixels, int width, int hegiht);
	Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_srv;
	Microsoft::WRL::ComPtr<ID3D11SamplerState> m_sampler;
};