#include "PostProcess.h"
#include "../Library/imgui/imgui.h"
#include "GpuProfiler.h"
#include <cmath>
#include <algorithm>

namespace
{
	bool Compile(const wchar_t* path, const char* target, ID3DBlob** out, const D3D_SHADER_MACRO* defines = nullptr)
	{
		Microsoft::WRL::ComPtr<ID3DBlob> err;
		HRESULT hr = D3DCompileFromFile(path, defines, D3D_COMPILE_STANDARD_FILE_INCLUDE, "main", target, 0, 0, out, &err);
		if (FAILED(hr))
		{
			if (err) OutputDebugStringA((const char*)err->GetBufferPointer());
			MessageBox(nullptr, path, L"PostProcess: shader compile failed", MB_OK);
			return false;
		}
		return true;
	}

	bool CreatePs(ID3D11Device* device, const wchar_t* path, ID3D11PixelShader** out, const D3D_SHADER_MACRO* defines = nullptr)
	{
		Microsoft::WRL::ComPtr<ID3DBlob> blob;
		if (!Compile(path, "ps_5_0", &blob, defines)) return false;
		return SUCCEEDED(device->CreatePixelShader(blob->GetBufferPointer(), blob->GetBufferSize(), nullptr, out));
	}
}

bool PostProcess::Target::Create(ID3D11Device* device, DXGI_FORMAT format, UINT width, UINT height)
{
	w = width; h = height;
	CD3D11_TEXTURE2D_DESC td(format, w, h, 1, 1, D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE);
	return SUCCEEDED(device->CreateTexture2D(&td, nullptr, &tex)) &&
		SUCCEEDED(device->CreateRenderTargetView(tex.Get(), nullptr, &rtv)) &&
		SUCCEEDED(device->CreateShaderResourceView(tex.Get(), nullptr, &srv));
}

bool PostProcess::Init(ID3D11Device* device, UINT width, UINT height, UINT depthSamples)
{
	m_width = width; m_height = height;
	Microsoft::WRL::ComPtr<ID3DBlob> vsBlob;
	if (!Compile(L"Engine/Shader/FullscreenVS.hlsl", "vs_5_0", &vsBlob)) return false;
	device->CreateVertexShader(vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), nullptr, &m_vs);
	// the passes that read depth are compiled for the depth buffer's kind (multisampled or not)
	const D3D_SHADER_MACRO depthMs[] = { { "DEPTH_MS", depthSamples > 1 ? "1" : "0" }, { nullptr, nullptr } };
	if (!CreatePs(device, L"Engine/Shader/ToneMapPS.hlsl", &m_ps, depthMs)) return false;
	if (!CreatePs(device, L"Engine/Shader/BloomDownPS.hlsl", &m_downPs, depthMs)) return false;
	if (!CreatePs(device, L"Engine/Shader/BloomUpPS.hlsl", &m_upPs, depthMs)) return false;
	if (!CreatePs(device, L"Engine/Shader/CinePrepPS.hlsl", &m_prepPs, depthMs)) return false;
	if (!CreatePs(device, L"Engine/Shader/DofPS.hlsl", &m_dofPs, depthMs)) return false;
	if (!CreatePs(device, L"Engine/Shader/ShaftsPS.hlsl", &m_shaftsPs, depthMs)) return false;

	CD3D11_BUFFER_DESC cbDesc(sizeof(Constants), D3D11_BIND_CONSTANT_BUFFER, D3D11_USAGE_DYNAMIC, D3D11_CPU_ACCESS_WRITE);
	if (FAILED(device->CreateBuffer(&cbDesc, nullptr, &m_cb))) return false;

	// the bloom mip chain: half, quarter, ... of the screen. R11G11B10 float: HDR at half the memory of RGBA16F
	UINT w = width, h = height;
	for (Target& l : m_levels)
	{
		w = (std::max)(1u, w / 2); h = (std::max)(1u, h / 2);
		if (!l.Create(device, DXGI_FORMAT_R11G11B10_FLOAT, w, h)) return false;
	}
	// R08 half-res work targets: prep (rgb + linear depth in a), depth of field (rgb + blur amount), shafts
	const UINT hw = (std::max)(1u, width / 2), hh = (std::max)(1u, height / 2);
	if (!m_half.Create(device, DXGI_FORMAT_R16G16B16A16_FLOAT, hw, hh)) return false;
	if (!m_dof.Create(device, DXGI_FORMAT_R16G16B16A16_FLOAT, hw, hh)) return false;
	if (!m_shafts.Create(device, DXGI_FORMAT_R11G11B10_FLOAT, hw, hh)) return false;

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

void PostProcess::SetFrameCamera(DirectX::FXMMATRIX viewProjCpu, DirectX::XMFLOAT3 camPos, DirectX::XMFLOAT3 lightDir,
	float nearZ, float farZ, DirectX::XMFLOAT3 focusPoint)
{
	using namespace DirectX;
	m_haveCamera = true;
	m_nearZ = nearZ; m_farZ = farZ;
	XMVECTOR cam = XMLoadFloat3(&camPos);
	m_focusDistance = XMVectorGetX(XMVector3Length(XMVectorSubtract(XMLoadFloat3(&focusPoint), cam)));
	// the sun on screen: a point far along the direction TO the sun (opposite to the way its light travels)
	XMVECTOR toSun = XMVectorNegate(XMVector3Normalize(XMLoadFloat3(&lightDir)));
	XMVECTOR clip = XMVector4Transform(XMVectorSetW(XMVectorAdd(cam, XMVectorScale(toSun, 1000.0f)), 1.0f), viewProjCpu);
	const float wClip = XMVectorGetW(clip);
	if (wClip <= 0.0f) { m_sunVisible = 0.0f; return; } // behind the camera: no rays
	m_sunUv[0] = XMVectorGetX(clip) / wClip * 0.5f + 0.5f;
	m_sunUv[1] = 0.5f - XMVectorGetY(clip) / wClip * 0.5f;
	// full strength on screen, fading out to nothing half a screen past the edge (rays still come in from off-screen)
	const float outside = (std::max)((std::max)(-m_sunUv[0], m_sunUv[0] - 1.0f), (std::max)(-m_sunUv[1], m_sunUv[1] - 1.0f));
	m_sunVisible = std::clamp(1.0f - outside / 0.5f, 0.0f, 1.0f);
}

void PostProcess::WriteConstants(ID3D11DeviceContext* context, float srcTexelX, float srcTexelY, int firstPass)
{
	D3D11_MAPPED_SUBRESOURCE mapped;
	if (FAILED(context->Map(m_cb.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) return;
	Constants* c = (Constants*)mapped.pData;
	*c = {};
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
	const bool cam = m_haveCamera && m_depth != nullptr;
	c->sunUv[0] = m_sunUv[0]; c->sunUv[1] = m_sunUv[1];
	c->sunVisible = (cam && m_shaftsOn) ? m_sunVisible : 0.0f;
	c->shaftIntensity = m_shaftIntensity; c->shaftDecay = m_shaftDecay; c->shaftDensity = m_shaftDensity;
	c->shaftThreshold = m_shaftThreshold; c->shaftSourceDepth = m_shaftSourceDepth;
	c->focusDistance = m_focusDistance; c->focusRange = m_focusRange;
	c->shaftColor[0] = m_shaftColor.x; c->shaftColor[1] = m_shaftColor.y; c->shaftColor[2] = m_shaftColor.z;
	c->farBlurDistance = (std::max)(1.0f, m_farBlurDistance); c->maxBlurPx = m_maxBlurPx;
	c->nearZ = m_nearZ; c->farZ = m_farZ;
	c->grain = m_grain; c->chroma = m_chroma; c->time = m_time;
	c->dofOn = (cam && m_dofOn) ? 1 : 0;
	c->halfTexel[0] = 1.0f / m_half.w; c->halfTexel[1] = 1.0f / m_half.h;
	context->Unmap(m_cb.Get(), 0);
}

void PostProcess::Fullscreen(ID3D11DeviceContext* context, ID3D11PixelShader* ps, ID3D11RenderTargetView* dst, UINT w, UINT h,
	float srcTexelX, float srcTexelY, int firstPass, std::initializer_list<ID3D11ShaderResourceView*> inputs)
{
	WriteConstants(context, srcTexelX, srcTexelY, firstPass);
	ID3D11ShaderResourceView* srvs[4] = {};
	context->PSSetShaderResources(0, 4, srvs); // dst may have been the input of the last pass
	context->OMSetRenderTargets(1, &dst, nullptr);
	D3D11_VIEWPORT vp{ 0.0f, 0.0f, (float)w, (float)h, 0.0f, 1.0f };
	context->RSSetViewports(1, &vp);
	context->PSSetShader(ps, nullptr, 0);
	int i = 0;
	for (ID3D11ShaderResourceView* s : inputs) if (i < 4) srvs[i++] = s;
	context->PSSetShaderResources(0, 4, srvs);
	context->Draw(3, 0);
}

void PostProcess::Apply(ID3D11DeviceContext* context, ID3D11ShaderResourceView* hdr, ID3D11ShaderResourceView* depth,
	ID3D11RenderTargetView* backBuffer)
{
	if (!m_ready) return;
	m_depth = depth;
	m_time += 1.0f / 60.0f;
	if (m_time > 1000.0f) m_time = 0.0f;

	// one triangle that covers the target, made in the vertex shader from SV_VertexID: no vertex buffer
	context->IASetInputLayout(nullptr);
	context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	context->VSSetShader(m_vs.Get(), nullptr, 0);
	context->PSSetConstantBuffers(0, 1, m_cb.GetAddressOf());
	context->PSSetSamplers(0, 1, m_linearClamp.GetAddressOf());
	context->OMSetDepthStencilState(nullptr, 0);
	context->RSSetState(nullptr);
	context->OMSetBlendState(nullptr, nullptr, 0xffffffff);
	context->OMSetRenderTargets(0, nullptr, nullptr); // the depth buffer leaves the output before it's read
	context->PSSetShaderResources(4, 1, &m_depth);    // t4 for every pass

	const bool cine = m_haveCamera && m_depth != nullptr;
	if (cine && (m_dofOn || m_shaftsOn))
	{
		const float hx = 1.0f / m_half.w, hy = 1.0f / m_half.h;
		Fullscreen(context, m_prepPs.Get(), m_half.rtv.Get(), m_half.w, m_half.h, 1.0f / m_width, 1.0f / m_height, 0, { hdr });
		if (m_dofOn) Fullscreen(context, m_dofPs.Get(), m_dof.rtv.Get(), m_dof.w, m_dof.h, hx, hy, 0, { m_half.srv.Get() });
		if (m_shaftsOn) Fullscreen(context, m_shaftsPs.Get(), m_shafts.rtv.Get(), m_shafts.w, m_shafts.h, hx, hy, 0, { m_half.srv.Get() });
	}

	if (m_bloomOn)
	{
		// down: scene -> 1/2 -> 1/4 ... each a 13-tap filtered shrink (the first also tames single hot pixels)
		ID3D11ShaderResourceView* src = hdr;
		float tx = 1.0f / m_width, ty = 1.0f / m_height;
		for (int i = 0; i < kBloomLevels; ++i)
		{
			Fullscreen(context, m_downPs.Get(), m_levels[i].rtv.Get(), m_levels[i].w, m_levels[i].h, tx, ty, i == 0, { src });
			src = m_levels[i].srv.Get();
			tx = 1.0f / m_levels[i].w; ty = 1.0f / m_levels[i].h;
		}
		// up: smallest -> ... -> 1/2, each tent-blurred and added onto the next bigger mip: a wide, smooth glow
		context->OMSetBlendState(m_additive.Get(), nullptr, 0xffffffff);
		for (int i = kBloomLevels - 1; i > 0; --i)
		{
			Fullscreen(context, m_upPs.Get(), m_levels[i - 1].rtv.Get(), m_levels[i - 1].w, m_levels[i - 1].h,
				1.0f / m_levels[i].w, 1.0f / m_levels[i].h, 0, { m_levels[i].srv.Get() });
		}
		context->OMSetBlendState(nullptr, nullptr, 0xffffffff);
	}

	// final: scene (+ fringing, + depth of field) + shafts + bloom -> exposure -> grade -> tone map -> sRGB -> grain
	Fullscreen(context, m_ps.Get(), backBuffer, m_width, m_height, 1.0f / m_width, 1.0f / m_height, 0,
		{ hdr, m_levels[0].srv.Get(), cine && m_dofOn ? m_dof.srv.Get() : nullptr, cine && m_shaftsOn ? m_shafts.srv.Get() : nullptr });

	// unbind: next frame writes these textures again (and the depth buffer is a depth target again)
	ID3D11ShaderResourceView* nulls[5] = {};
	context->PSSetShaderResources(0, 5, nulls);
	m_haveCamera = false; // the scene sets it again next frame (the title never does)
	m_depth = nullptr;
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

	ImGui::SeparatorText("Depth of field (R08)");
	ImGui::Checkbox("Depth of field", &m_dofOn);
	ImGui::SliderFloat("Sharp range past the fighters (m)", &m_focusRange, 0.0f, 40.0f);
	ImGui::SliderFloat("Blur grows over (m)", &m_farBlurDistance, 1.0f, 150.0f);
	ImGui::SliderFloat("Max blur (half-res px)", &m_maxBlurPx, 0.0f, 16.0f);

	ImGui::SeparatorText("Light shafts (R08)");
	ImGui::Checkbox("Light shafts", &m_shaftsOn);
	ImGui::SliderFloat("Shaft strength", &m_shaftIntensity, 0.0f, 2.0f);
	ImGui::SliderFloat("Shaft length (decay)", &m_shaftDecay, 0.85f, 0.995f, "%.3f");
	ImGui::SliderFloat("Shaft reach", &m_shaftDensity, 0.1f, 1.5f);
	ImGui::SliderFloat("Shaft source brightness", &m_shaftThreshold, 0.0f, 4.0f);
	ImGui::SliderFloat("Shaft source distance (m)", &m_shaftSourceDepth, 5.0f, 300.0f);
	ImGui::ColorEdit3("Shaft colour", &m_shaftColor.x, ImGuiColorEditFlags_Float | ImGuiColorEditFlags_HDR);
	ImGui::TextDisabled("sun on screen: %.2f, %.2f  (strength %.2f)", m_sunUv[0], m_sunUv[1], m_sunVisible);

	ImGui::SeparatorText("Lens & film (R08)");
	ImGui::SliderFloat("Film grain", &m_grain, 0.0f, 0.15f, "%.3f");
	ImGui::SliderFloat("Colour fringing", &m_chroma, 0.0f, 2.0f);
}

void PostProcess::DrawRenderDebugUI()
{
	int view = (int)m_view;
	ImGui::Combo("View", &view, "Final\0No post (HDR clipped, no bloom/grade/tone map)\0Bloom only\0Exposure false colour\0Luminance\0"
		"Depth of field blur amount\0Light shafts only\0");
	m_view = (View)view;
	if (m_view == View::ExposureFalseColor)
		ImGui::TextWrapped("False colour, in stops from middle grey after exposure: blue < -4 (crushed), "
			"cyan -4..-2, grey normal, green = middle grey +-0.5 (faces / key subject), yellow +2..+3, red > +3 (blown)");
	ImGui::SeparatorText("GPU time per pass");
	GpuProfiler::Get().DrawUI();
}
