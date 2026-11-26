#pragma once
#include "../pch.h"

class Texture
{
public:
	// srgb: colour images (decoded to linear light). false: data, read as stored (normal maps)
	bool Load(ID3D11Device* device, const std::string& filepath, bool srgb = true);
	bool LoadFromMemory(ID3D11Device* device, const unsigned char* data, int size);
	void Bind(ID3D11DeviceContext* context, UINT slot = 0) const;
private:
	bool UploadPixels(ID3D11Device* device, const unsigned char* pixels, int width, int hegiht, bool srgb = true);
	Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_srv;
	Microsoft::WRL::ComPtr<ID3D11SamplerState> m_sampler;
};