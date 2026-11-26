#include "ShadowMap.h"
#include "SettingsClamp.h"
#include "../Shader/ShaderSlots.hlsli"
#include "../Library/imgui/imgui.h"
#include <cmath>

using namespace DirectX;

bool ShadowMap::Init(ID3D11Device* device, UINT size)
{
	m_size = size;
	// typeless: the same memory is written as depth (D32) and read as a float texture (R32)
	CD3D11_TEXTURE2D_DESC td(DXGI_FORMAT_R32_TYPELESS, size, size, 1, 1,
		D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE);
	if (FAILED(device->CreateTexture2D(&td, nullptr, &m_tex))) return false;
	CD3D11_DEPTH_STENCIL_VIEW_DESC dsvd(D3D11_DSV_DIMENSION_TEXTURE2D, DXGI_FORMAT_D32_FLOAT);
	if (FAILED(device->CreateDepthStencilView(m_tex.Get(), &dsvd, &m_dsv))) return false;
	CD3D11_SHADER_RESOURCE_VIEW_DESC srvd(D3D11_SRV_DIMENSION_TEXTURE2D, DXGI_FORMAT_R32_FLOAT);
	if (FAILED(device->CreateShaderResourceView(m_tex.Get(), &srvd, &m_srv))) return false;

	// comparison sampler: the GPU compares 4 texels against the pixel's depth and blends the 0/1 results
	// (hardware PCF), so each tap already gives a soft value instead of a hard step
	D3D11_SAMPLER_DESC sd = {};
	sd.Filter = D3D11_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT;
	sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_BORDER;
	sd.BorderColor[0] = sd.BorderColor[1] = sd.BorderColor[2] = sd.BorderColor[3] = 1.0f; // outside the map = lit
	sd.ComparisonFunc = D3D11_COMPARISON_LESS_EQUAL;
	sd.MaxLOD = D3D11_FLOAT32_MAX;
	if (FAILED(device->CreateSamplerState(&sd, &m_cmpSampler))) return false;

	// slope-scaled bias: surfaces at a grazing angle to the sun need more push, or they shadow themselves (acne)
	D3D11_RASTERIZER_DESC rd = {};
	rd.FillMode = D3D11_FILL_SOLID;
	rd.CullMode = D3D11_CULL_NONE; // the meshes are drawn without culling in the main pass too
	rd.DepthClipEnable = FALSE;    // casters behind the box's near plane still cast (pancaking)
	rd.SlopeScaledDepthBias = 1.5f;
	if (FAILED(device->CreateRasterizerState(&rd, &m_rs))) return false;

	CD3D11_BUFFER_DESC cbd(sizeof(Constants), D3D11_BIND_CONSTANT_BUFFER, D3D11_USAGE_DYNAMIC, D3D11_CPU_ACCESS_WRITE);
	return SUCCEEDED(device->CreateBuffer(&cbd, nullptr, &m_cb));
}

void ShadowMap::Setup(XMFLOAT3 focus, XMFLOAT3 lightDir, const ShadowSettings& settings)
{
	m_halfSize = settings.halfSize;
	const float depthRange = settings.depthRange;
	XMVECTOR dir = XMVector3Normalize(XMLoadFloat3(&lightDir));
	XMVECTOR up = std::fabs(XMVectorGetY(dir)) > 0.99f ? XMVectorSet(0, 0, 1, 0) : XMVectorSet(0, 1, 0, 0);
	// the sun's view only depends on its direction (looking from the origin); the box moves instead of the eye
	XMMATRIX view = XMMatrixLookToLH(XMVectorZero(), dir, up);

	// snap the box centre to whole texels: when the fighters move, the map slides by full texels, so shadow
	// edges don't crawl / shimmer (stable shadow maps, Valient: Killzone 2 / ShaderX6)
	XMFLOAT3 f;
	XMStoreFloat3(&f, XMVector3TransformCoord(XMLoadFloat3(&focus), view));
	const float texelWorld = (2.0f * m_halfSize) / (float)m_size;
	f.x = std::floor(f.x / texelWorld) * texelWorld;
	f.y = std::floor(f.y / texelWorld) * texelWorld;

	XMMATRIX proj = XMMatrixOrthographicOffCenterLH(f.x - m_halfSize, f.x + m_halfSize, f.y - m_halfSize, f.y + m_halfSize,
		f.z - depthRange * 0.5f, f.z + depthRange * 0.5f);
	XMStoreFloat4x4(&m_view, view);
	XMStoreFloat4x4(&m_proj, proj);
}

XMMATRIX ShadowMap::GetShaderView() const { return XMMatrixTranspose(XMLoadFloat4x4(&m_view)); }
XMMATRIX ShadowMap::GetShaderProjection() const { return XMMatrixTranspose(XMLoadFloat4x4(&m_proj)); }

void ShadowMap::Begin(ID3D11DeviceContext* context)
{
	// the main pass's targets and viewport, put back in End()
	m_savedRtv.Reset(); m_savedDsv.Reset();
	context->OMGetRenderTargets(1, m_savedRtv.GetAddressOf(), m_savedDsv.GetAddressOf());
	UINT n = 1;
	context->RSGetViewports(&n, &m_savedViewport);

	ID3D11ShaderResourceView* none = nullptr;
	context->PSSetShaderResources(SLOT_TEX_SHADOW, 1, &none); // the map can't be read while it's written
	context->OMSetRenderTargets(0, nullptr, m_dsv.Get()); // depth only: no colour target
	context->ClearDepthStencilView(m_dsv.Get(), D3D11_CLEAR_DEPTH, 1.0f, 0);
	D3D11_VIEWPORT vp{ 0.0f, 0.0f, (float)m_size, (float)m_size, 0.0f, 1.0f };
	context->RSSetViewports(1, &vp);
	context->RSSetState(m_rs.Get());
}

void ShadowMap::End(ID3D11DeviceContext* context)
{
	context->OMSetRenderTargets(1, m_savedRtv.GetAddressOf(), m_savedDsv.Get());
	context->RSSetViewports(1, &m_savedViewport);
	context->RSSetState(nullptr);
	m_savedRtv.Reset(); m_savedDsv.Reset();
}

void ShadowMap::Upload(ID3D11DeviceContext* context, const ShadowSettings& settings, bool on)
{
	D3D11_MAPPED_SUBRESOURCE mapped;
	if (SUCCEEDED(context->Map(m_cb.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped)))
	{
		Constants* c = (Constants*)mapped.pData;
		XMStoreFloat4x4(&c->lightViewProj, XMMatrixTranspose(XMLoadFloat4x4(&m_view) * XMLoadFloat4x4(&m_proj)));
		c->texel = 1.0f / (float)m_size;
		c->strength = on ? settings.strength : 0.0f;
		c->normalOffsetWorld = settings.normalOffset * (2.0f * m_halfSize) / (float)m_size;
		c->depthBias = settings.depthBias;
		c->pcfRadius = settings.pcfRadius;
		context->Unmap(m_cb.Get(), 0);
	}
	context->PSSetConstantBuffers(SLOT_CB_SHADOW, 1, m_cb.GetAddressOf());
	ID3D11ShaderResourceView* srv = on ? m_srv.Get() : nullptr;
	context->PSSetShaderResources(SLOT_TEX_SHADOW, 1, &srv);
	context->PSSetSamplers(SLOT_SAMP_SHADOW, 1, m_cmpSampler.GetAddressOf());
}

void ShadowMap::Bind(ID3D11DeviceContext* context, const ShadowSettings& settings)
{
	Upload(context, settings, settings.enabled);
}

void ShadowMap::BindNone(ID3D11DeviceContext* context)
{
	Upload(context, ShadowSettings{}, false);
}

void ShadowSettings::DrawTuningUI(unsigned mapSize)
{
	ImGui::Checkbox("Shadows", &enabled);
	ImGui::SliderFloat("Area half size (m)", &halfSize, 3.0f, 40.0f);
	ImGui::SliderFloat("Depth range along the sun (m)", &depthRange, 10.0f, 400.0f);
	ImGui::SliderFloat("Strength", &strength, 0.0f, 1.0f);
	ImGui::SliderInt("Softness (PCF radius)", &pcfRadius, 0, 4);
	ImGui::SliderFloat("Normal offset (texels)", &normalOffset, 0.0f, 5.0f);
	ImGui::SliderFloat("Depth bias", &depthBias, 0.0f, 0.01f, "%.4f");
	ImGui::TextDisabled("%u px map, %.1f cm per texel", mapSize, 100.0f * 2.0f * halfSize / (float)mapSize);
}

void ShadowSettings::Validate()
{
	SettingsClamp::Clamp(halfSize, 3.0f, 40.0f);
	SettingsClamp::Clamp(depthRange, 10.0f, 400.0f);
	SettingsClamp::Clamp(strength, 0.0f, 1.0f);
	SettingsClamp::Clamp(normalOffset, 0.0f, 5.0f);
	SettingsClamp::Clamp(depthBias, 0.0f, 0.01f);
	SettingsClamp::Clamp(pcfRadius, 0, 4); // (2r+1)^2 taps per pixel: a big radius would stall the GPU
}
