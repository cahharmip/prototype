#include "PostProcess.h"
#include "../Library/imgui/imgui.h"
#include "GpuProfiler.h"
#include <cmath>
#include <algorithm>

namespace
{
	bool Compile(const wchar_t* path, const char* target, ID3DBlob** out)
	{
		Microsoft::WRL::ComPtr<ID3DBlob> err;
		HRESULT hr = D3DCompileFromFile(path, nullptr, D3D_COMPILE_STANDARD_FILE_INCLUDE, "main", target, 0, 0, out, &err);
		if (FAILED(hr))
		{
			if (err) OutputDebugStringA((const char*)err->GetBufferPointer());
			MessageBox(nullptr, path, L"PostProcess: shader compile failed", MB_OK);
			return false;
		}
		return true;
	}

	bool CreatePs(ID3D11Device* device, const wchar_t* path, ID3D11PixelShader** out)
	{
		Microsoft::WRL::ComPtr<ID3DBlob> blob;
		if (!Compile(path, "ps_5_0", &blob)) return false;
		return SUCCEEDED(device->CreatePixelShader(blob->GetBufferPointer(), blob->GetBufferSize(), nullptr, out));
	}
}

bool PostProcess::Init(ID3D11Device* device, UINT width, UINT height)
{
	m_width = width; m_height = height;
	Microsoft::WRL::ComPtr<ID3DBlob> vsBlob;
	if (!Compile(L"Engine/Shader/FullscreenVS.hlsl", "vs_5_0", &vsBlob)) return false;
	device->CreateVertexShader(vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), nullptr, &m_vs);
	if (!CreatePs(device, L"Engine/Shader/ToneMapPS.hlsl", &m_ps)) return false;
	if (!CreatePs(device, L"Engine/Shader/BloomDownPS.hlsl", &m_downPs)) return false;
	if (!CreatePs(device, L"Engine/Shader/BloomUpPS.hlsl", &m_upPs)) return false;

	CD3D11_BUFFER_DESC cbDesc(sizeof(Constants), D3D11_BIND_CONSTANT_BUFFER, D3D11_USAGE_DYNAMIC, D3D11_CPU_ACCESS_WRITE);
	if (FAILED(device->CreateBuffer(&cbDesc, nullptr, &m_cb))) return false;

	// the bloom mip chain: half, quarter, ... of the screen. R11G11B10 float: HDR at half the memory of RGBA16F
	UINT w = width, h = height;
	for (Level& l : m_levels)
	{
		w = (std::max)(1u, w / 2); h = (std::max)(1u, h / 2);
		l.w = w; l.h = h;
		CD3D11_TEXTURE2D_DESC td(DXGI_FORMAT_R11G11B10_FLOAT, w, h, 1, 1, D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE);
		if (FAILED(device->CreateTexture2D(&td, nullptr, &l.tex)) ||
			FAILED(device->CreateRenderTargetView(l.tex.Get(), nullptr, &l.rtv)) ||
			FAILED(device->CreateShaderResourceView(l.tex.Get(), nullptr, &l.srv))) return false;
	}

	D3D11_SAMPLER_DESC sd = {};
	sd.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR; // each tap already averages 4 texels: half the fetches
	sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
	sd.MaxLOD = D3D11_FLOAT32_MAX;
	if (FAILED(device->CreateSamplerState(&sd, &m_linearClamp))) return false;

	D3D11_BLEND_DESC bd = {};
	bd.RenderTarget[0].BlendEnable = TRUE; // upsample: the blurred smaller mip is ADDED onto the bigger one
	bd.RenderTarget[0].SrcBlend = bd.RenderTarget[0].DestBlend = D3D11_BLEND_ONE;
	bd.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
	bd.RenderTarget[0].SrcBlendAlpha = bd.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_ONE;
	bd.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
	bd.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
	if (FAILED(device->CreateBlendState(&bd, &m_additive))) return false;

	m_ready = true;
	return true;
}

void PostProcess::Fullscreen(ID3D11DeviceContext* context, ID3D11PixelShader* ps, ID3D11ShaderResourceView* src,
	ID3D11RenderTargetView* dst, UINT w, UINT h, float srcTexelX, float srcTexelY, int firstPass,
	ID3D11ShaderResourceView* src2)
{
	D3D11_MAPPED_SUBRESOURCE mapped;
	if (SUCCEEDED(context->Map(m_cb.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped)))
	{
		Constants* c = (Constants*)mapped.pData;
		c->exposure = std::exp2(m_exposureEV);
		c->op = (int)m_operator;
		c->bloomIntensity = m_bloomOn ? m_bloomIntensity : 0.0f;
		c->bloomThreshold = m_bloomThreshold;
		c->srcTexel[0] = srcTexelX; c->srcTexel[1] = srcTexelY;
		c->bloomRadius = m_bloomRadius;
		c->firstPass = firstPass;
		c->temperature = m_temperature; c->contrast = m_contrast; c->saturation = m_saturation; c->vignette = m_vignette;
		c->shadowTint[0] = m_shadowTint.x; c->shadowTint[1] = m_shadowTint.y; c->shadowTint[2] = m_shadowTint.z;
		c->highlightTint[0] = m_highlightTint.x; c->highlightTint[1] = m_highlightTint.y; c->highlightTint[2] = m_highlightTint.z;
		c->gradeOn = m_gradeOn ? 1 : 0;
		c->debugView = (int)m_view;
		context->Unmap(m_cb.Get(), 0);
	}
	ID3D11ShaderResourceView* nulls[2] = {};
	context->PSSetShaderResources(0, 2, nulls); // dst may have been the input of the last pass
	context->OMSetRenderTargets(1, &dst, nullptr);
	D3D11_VIEWPORT vp{ 0.0f, 0.0f, (float)w, (float)h, 0.0f, 1.0f };
	context->RSSetViewports(1, &vp);
	context->PSSetShader(ps, nullptr, 0);
	ID3D11ShaderResourceView* srvs[2] = { src, src2 };
	context->PSSetShaderResources(0, 2, srvs);
	context->Draw(3, 0);
}

void PostProcess::Apply(ID3D11DeviceContext* context, ID3D11ShaderResourceView* hdr, ID3D11RenderTargetView* backBuffer)
{
	if (!m_ready) return;

	// one triangle that covers the target, made in the vertex shader from SV_VertexID: no vertex buffer
	context->IASetInputLayout(nullptr);
	context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	context->VSSetShader(m_vs.Get(), nullptr, 0);
	context->PSSetConstantBuffers(0, 1, m_cb.GetAddressOf());
	context->PSSetSamplers(0, 1, m_linearClamp.GetAddressOf());
	context->OMSetDepthStencilState(nullptr, 0);
	context->RSSetState(nullptr);

	if (m_bloomOn)
	{
		// down: scene -> 1/2 -> 1/4 ... each a 13-tap filtered shrink (the first also tames single hot pixels)
		context->OMSetBlendState(nullptr, nullptr, 0xffffffff);
		ID3D11ShaderResourceView* src = hdr;
		float tx = 1.0f / m_width, ty = 1.0f / m_height;
		for (int i = 0; i < kBloomLevels; ++i)
		{
			Fullscreen(context, m_downPs.Get(), src, m_levels[i].rtv.Get(), m_levels[i].w, m_levels[i].h, tx, ty, i == 0);
			src = m_levels[i].srv.Get();
			tx = 1.0f / m_levels[i].w; ty = 1.0f / m_levels[i].h;
		}
		// up: smallest -> ... -> 1/2, each tent-blurred and added onto the next bigger mip: a wide, smooth glow
		context->OMSetBlendState(m_additive.Get(), nullptr, 0xffffffff);
		for (int i = kBloomLevels - 1; i > 0; --i)
		{
			Fullscreen(context, m_upPs.Get(), m_levels[i].srv.Get(), m_levels[i - 1].rtv.Get(), m_levels[i - 1].w, m_levels[i - 1].h,
				1.0f / m_levels[i].w, 1.0f / m_levels[i].h, 0);
		}
	}

	// final: scene + bloom -> exposure -> grade -> tone map -> sRGB, onto the back buffer
	context->OMSetBlendState(nullptr, nullptr, 0xffffffff);
	Fullscreen(context, m_ps.Get(), hdr, backBuffer, m_width, m_height, 1.0f / m_width, 1.0f / m_height, 0,
		m_levels[0].srv.Get());

	// unbind: next frame writes these textures again, and a texture can't be bound as input and output
	ID3D11ShaderResourceView* nulls[2] = {};
	context->PSSetShaderResources(0, 2, nulls);
}

void PostProcess::DrawTuningUI()
{
	ImGui::SliderFloat("Exposure (EV)", &m_exposureEV, -4.0f, 4.0f, "%.2f");
	int op = (int)m_operator;
	ImGui::Combo("Tone map", &op, "Clamp (no tone map)\0ACES (Hill fit)\0Khronos PBR Neutral\0");
	m_operator = (Operator)op;
	ImGui::TextDisabled("Clamp = what 8-bit did before: bright values clip to flat white");

	ImGui::SeparatorText("Bloom (R03)");
	ImGui::Checkbox("Bloom", &m_bloomOn);
	ImGui::SliderFloat("Bloom intensity", &m_bloomIntensity, 0.0f, 0.3f, "%.3f");
	ImGui::SliderFloat("Bloom threshold", &m_bloomThreshold, 0.0f, 4.0f);
	ImGui::SliderFloat("Bloom radius", &m_bloomRadius, 0.5f, 3.0f);

	ImGui::SeparatorText("Grade (R04)");
	ImGui::Checkbox("Grade", &m_gradeOn);
	ImGui::SliderFloat("Temperature", &m_temperature, -0.5f, 0.5f);
	ImGui::SliderFloat("Contrast", &m_contrast, 0.5f, 2.0f);
	ImGui::SliderFloat("Saturation", &m_saturation, 0.0f, 2.0f);
	ImGui::ColorEdit3("Shadow tint", &m_shadowTint.x, ImGuiColorEditFlags_Float | ImGuiColorEditFlags_HDR);
	ImGui::ColorEdit3("Highlight tint", &m_highlightTint.x, ImGuiColorEditFlags_Float | ImGuiColorEditFlags_HDR);
	ImGui::SliderFloat("Vignette", &m_vignette, 0.0f, 1.0f);
}

void PostProcess::DrawRenderDebugUI()
{
	int view = (int)m_view;
	ImGui::Combo("View", &view, "Final\0No post (HDR clipped, no bloom/grade/tone map)\0Bloom only\0Exposure false colour\0Luminance\0");
	m_view = (View)view;
	if (m_view == View::ExposureFalseColor)
		ImGui::TextWrapped("False colour, in stops from middle grey after exposure: blue < -4 (crushed), "
			"cyan -4..-2, grey normal, green = middle grey +-0.5 (faces / key subject), yellow +2..+3, red > +3 (blown)");
	ImGui::SeparatorText("GPU time per pass");
	GpuProfiler::Get().DrawUI();
}
