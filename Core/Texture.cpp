#define STB_IMAGE_IMPLEMENTATION
#define STBI_WINDOWS_UTF8
#include "../Library/stb_image.h"
#include "Texture.h"

bool Texture::Load(ID3D11Device* device, const std::wstring& filepath)
{
	char path[1024];
	stbi_convert_wchar_to_utf8(path, sizeof(path), filepath.c_str());

	int width, height, channels;
	unsigned char* pixels = stbi_load(path, &width, &height, &channels, 4);
	if (!pixels) return false;

	bool status = UploadPixels(device, pixels, width, height);
	stbi_image_free(pixels); // CPU copy already no Longer needed

	return status;
}

bool Texture::LoadFromMemory(ID3D11Device* device, const unsigned char* data, int size)
{
	int width, height, channels;
	unsigned char* pixels = stbi_load_from_memory(data, size, &width, &height, &channels, 4);
	if (!pixels) return false;
	bool status = UploadPixels(device, pixels, width, height);
	stbi_image_free(pixels); // CPU copy already no Longer needed
	return status;
}

void Texture::Bind(ID3D11DeviceContext* context, UINT slot) const
{
	context->PSSetShaderResources(slot, 1, m_srv.GetAddressOf());
	context->PSSetSamplers(slot, 1, m_sampler.GetAddressOf());
}

bool Texture::UploadPixels(ID3D11Device* device, const unsigned char* pixels, int width, int height)
{
	D3D11_TEXTURE2D_DESC desc = {};
	desc.Width = width;
	desc.Height = height;
	desc.MipLevels = 1; // only if using MIPMAPs
	desc.ArraySize = 1;
	desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	desc.SampleDesc.Count = 1;
	desc.SampleDesc.Quality = 0;
	desc.Usage = D3D11_USAGE_DEFAULT;
	desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;

	D3D11_SUBRESOURCE_DATA data = {};
	data.pSysMem = pixels;
	data.SysMemPitch = width * 4; // 4 bytes per pixel (RGBA)

	Microsoft::WRL::ComPtr<ID3D11Texture2D> texture;
	HRESULT hr = device->CreateTexture2D(&desc, &data, &texture);
	if (FAILED(hr))
	{
		MessageBox(nullptr, L"Create Texture 2D on GPU Failed", L"Error", MB_OK);
		return false;
	}

	// create shader resource view
	D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc = {};
	srvDesc.Format = desc.Format;
	srvDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
	srvDesc.Texture2D.MostDetailedMip = 0;
	srvDesc.Texture2D.MipLevels = 1;
	hr = device->CreateShaderResourceView(texture.Get(), &srvDesc, &m_srv);
	if (FAILED(hr))
	{
		MessageBox(nullptr, L"Create Shader Resource View Failed", L"Error", MB_OK);
		return false;
	}

	// create sampler for texture
	D3D11_SAMPLER_DESC sampDesc = {};
	sampDesc.Filter = D3D11_FILTER_MIN_MAG_MIP_POINT;
	sampDesc.AddressU = D3D11_TEXTURE_ADDRESS_WRAP;
	sampDesc.AddressV = D3D11_TEXTURE_ADDRESS_WRAP;
	sampDesc.AddressW = D3D11_TEXTURE_ADDRESS_WRAP;
	hr = device->CreateSamplerState(&sampDesc, &m_sampler);
	if (FAILED(hr))
	{
		MessageBox(nullptr, L"Create Sampler State Failed", L"Error", MB_OK);
		return false;
	}

	return true;
}

