#include "PostProcess.h"
#include "../Library/imgui/imgui.h"
#include "GpuProfiler.h"
#include "SettingsClamp.h"
#include <cmath>
#include <algorithm>

namespace
{
	// R09b named constants (not tuning: fixed facts of the method)
	constexpr float kNoFocus = 1e6f;          // focus distance meaning "no subject": no depth of field
	constexpr float kSunProjectDistance = 1000.0f; // the sun is placed this far along its direction to find it on screen
	constexpr float kSunFadeMargin = 0.5f;    // rays fade out over half a screen past the edge (screen-UV units)
	constexpr float kTimeWrap = 1000.0f;      // the grain's clock wraps (keeps float precision)
	constexpr float kEchoStepSeconds = 1.0f / 60.0f; // the echo's numbers are per 1/60 s (the game's tick)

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
	tex.Reset(); rtv.Reset(); srv.Reset();
	w = width; h = height;
	CD3D11_TEXTURE2D_DESC td(format, w, h, 1, 1, D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE);
	return SUCCEEDED(device->CreateTexture2D(&td, nullptr, &tex)) &&
		SUCCEEDED(device->CreateRenderTargetView(tex.Get(), nullptr, &rtv)) &&
		SUCCEEDED(device->CreateShaderResourceView(tex.Get(), nullptr, &srv));
}

bool PostProcess::Init(ID3D11Device* device, UINT width, UINT height, UINT depthSamples)
{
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
	if (!CreatePs(device, L"Engine/Shader/EdgeEchoPS.hlsl", &m_echoPs, depthMs)) return false;
	if (!CreatePs(device, L"Engine/Shader/EdgeEchoMixPS.hlsl", &m_echoMixPs, depthMs)) return false;

	CD3D11_BUFFER_DESC cbDesc(sizeof(Constants), D3D11_BIND_CONSTANT_BUFFER, D3D11_USAGE_DYNAMIC, D3D11_CPU_ACCESS_WRITE);
	if (FAILED(device->CreateBuffer(&cbDesc, nullptr, &m_cb))) return false;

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

	m_ready = CreateTargets(device, width, height);
	return m_ready;
}

bool PostProcess::CreateTargets(ID3D11Device* device, UINT width, UINT height)
{
	m_width = width; m_height = height;
	// the bloom mip chain: half, quarter, ... of the screen. R11G11B10 float: HDR at half the memory of RGBA16F
	UINT w = width, h = height;
	for (Target& l : m_levels)
	{
		w = (std::max)(1u, w / 2); h = (std::max)(1u, h / 2);
		if (!l.Create(device, DXGI_FORMAT_R11G11B10_FLOAT, w, h)) return false;
	}
	// R08 half-res work targets: prep (rgb + linear depth in a), depth of field (rgb + blur amount), shafts
	const UINT hw = (std::max)(1u, width / 2), hh = (std::max)(1u, height / 2);
	m_echoValid = false; // new targets hold nothing yet
	// D-45 echo: 16-bit float history (a trail is many small blends: R11G11B10 would band), the mix at full res
	return m_half.Create(device, DXGI_FORMAT_R16G16B16A16_FLOAT, hw, hh) &&
		m_dof.Create(device, DXGI_FORMAT_R16G16B16A16_FLOAT, hw, hh) &&
		m_shafts.Create(device, DXGI_FORMAT_R11G11B10_FLOAT, hw, hh) &&
		m_echoHistory[0].Create(device, DXGI_FORMAT_R16G16B16A16_FLOAT, hw, hh) &&
		m_echoHistory[1].Create(device, DXGI_FORMAT_R16G16B16A16_FLOAT, hw, hh) &&
		m_echoScene.Create(device, DXGI_FORMAT_R16G16B16A16_FLOAT, width, height);
}

bool PostProcess::Resize(ID3D11Device* device, UINT width, UINT height)
{
	m_ready = CreateTargets(device, width, height);
	return m_ready;
}

void PostProcess::ComputeView(const PostView& view)
{
	using namespace DirectX;
	m_haveView = true;
	m_nearZ = view.nearZ; m_farZ = view.farZ;
	XMVECTOR cam = XMLoadFloat3(&view.cameraPos);
	m_focusDistance = view.hasFocus ? XMVectorGetX(XMVector3Length(XMVectorSubtract(XMLoadFloat3(&view.focusPoint), cam))) : kNoFocus;
	// the sun on screen: a point far along the direction TO the sun (opposite to the way its light travels)
	XMVECTOR toSun = XMVectorNegate(XMVector3Normalize(XMLoadFloat3(&view.lightDir)));
	XMVECTOR clip = XMVector4Transform(XMVectorSetW(XMVectorAdd(cam, XMVectorScale(toSun, kSunProjectDistance)), 1.0f), XMLoadFloat4x4(&view.viewProjCpu));
	const float wClip = XMVectorGetW(clip);
	if (wClip <= 0.0f) { m_sunVisible = 0.0f; return; } // behind the camera: no rays
	m_sunUv[0] = XMVectorGetX(clip) / wClip * 0.5f + 0.5f;
	m_sunUv[1] = 0.5f - XMVectorGetY(clip) / wClip * 0.5f;
	// full strength on screen, fading out to nothing half a screen past the edge (rays still come in from off-screen)
	const float outside = (std::max)((std::max)(-m_sunUv[0], m_sunUv[0] - 1.0f), (std::max)(-m_sunUv[1], m_sunUv[1] - 1.0f));
	m_sunVisible = std::clamp(1.0f - outside / kSunFadeMargin, 0.0f, 1.0f);
}

void PostProcess::WriteConstants(ID3D11DeviceContext* context, float srcTexelX, float srcTexelY, int firstPass)
{
	const PostSettings& s = *m_settings;
	D3D11_MAPPED_SUBRESOURCE mapped;
	if (FAILED(context->Map(m_cb.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) return;
	Constants* c = (Constants*)mapped.pData;
	*c = {};
	c->exposure = std::exp2(s.exposureEV);
	c->op = (int)s.op;
	c->bloomIntensity = s.bloomOn ? s.bloomIntensity : 0.0f;
	c->bloomThreshold = s.bloomThreshold;
	c->srcTexel[0] = srcTexelX; c->srcTexel[1] = srcTexelY;
	c->bloomRadius = s.bloomRadius;
	c->firstPass = firstPass;
	c->temperature = s.temperature; c->contrast = s.contrast; c->saturation = s.saturation; c->vignette = s.vignette;
	c->shadowTint[0] = s.shadowTint.x; c->shadowTint[1] = s.shadowTint.y; c->shadowTint[2] = s.shadowTint.z;
	c->highlightTint[0] = s.highlightTint.x; c->highlightTint[1] = s.highlightTint.y; c->highlightTint[2] = s.highlightTint.z;
	c->gradeOn = s.gradeOn ? 1 : 0;
	c->debugView = (int)m_view;
	const bool cam = m_haveView && m_depth != nullptr;
	c->sunUv[0] = m_sunUv[0]; c->sunUv[1] = m_sunUv[1];
	c->sunVisible = (cam && s.shaftsOn) ? m_sunVisible : 0.0f;
	c->shaftIntensity = s.shaftIntensity; c->shaftDecay = s.shaftDecay; c->shaftDensity = s.shaftDensity;
	c->shaftThreshold = s.shaftThreshold; c->shaftSourceDepth = s.shaftSourceDepth;
	c->focusDistance = m_focusDistance; c->focusRange = s.focusRange;
	c->shaftColor[0] = s.shaftColor.x; c->shaftColor[1] = s.shaftColor.y; c->shaftColor[2] = s.shaftColor.z;
	c->farBlurDistance = (std::max)(1.0f, s.farBlurDistance); c->maxBlurPx = s.maxBlurPx;
	c->nearZ = m_nearZ; c->farZ = m_farZ;
	c->grain = s.grain; c->chroma = s.chroma; c->time = m_time;
	c->dofOn = (cam && s.dofOn && m_focusDistance < kNoFocus) ? 1 : 0;
	c->halfTexel[0] = 1.0f / m_half.w; c->halfTexel[1] = 1.0f / m_half.h;
	c->echoStrength = m_echo.strength; c->echoPersistence = m_echo.persistence; c->echoPush = m_echo.push; c->echoWobble = m_echo.wobble;
	c->echoInner = m_echo.inner; c->echoOuter = m_echo.outer; c->echoMix = m_echo.mix; c->echoFirst = m_echoFirst;
	c->echoTint[0] = m_echo.tint.x; c->echoTint[1] = m_echo.tint.y; c->echoTint[2] = m_echo.tint.z; c->echoStreaks = m_echo.streaks;
	c->rayCount = m_echo.rayCount; c->rayDrift = m_echo.rayDrift; c->rayContrast = m_echo.rayContrast; c->rayCut = m_echo.rayCut;
	c->rayDetail = m_echo.rayDetail; c->rayDetailScale = m_echo.rayDetailScale; c->rayDetailSpeed = m_echo.rayDetailSpeed;
	c->gustWaves = m_echo.gustWaves; c->gustSpeed = m_echo.gustSpeed; c->gustDetail = m_echo.gustDetail;
	c->gustDetailWaves = m_echo.gustDetailWaves; c->gustDetailSpeed = m_echo.gustDetailSpeed;
	context->Unmap(m_cb.Get(), 0);
}

void PostProcess::Fullscreen(ID3D11DeviceContext* context, ID3D11PixelShader* ps, ID3D11RenderTargetView* dst, UINT w, UINT h,
	float srcTexelX, float srcTexelY, int firstPass, std::initializer_list<ID3D11ShaderResourceView*> inputs)
{
	WriteConstants(context, srcTexelX, srcTexelY, firstPass);
	ID3D11ShaderResourceView* srvs[4] = {};
	context->PSSetShaderResources(SLOT_TEX_POST_IN0, 4, srvs); // dst may have been the input of the last pass
	context->OMSetRenderTargets(1, &dst, nullptr);
	D3D11_VIEWPORT vp{ 0.0f, 0.0f, (float)w, (float)h, 0.0f, 1.0f };
	context->RSSetViewports(1, &vp);
	context->PSSetShader(ps, nullptr, 0);
	int i = 0;
	for (ID3D11ShaderResourceView* s : inputs) if (i < 4) srvs[i++] = s;
	context->PSSetShaderResources(SLOT_TEX_POST_IN0, 4, srvs);
	context->Draw(3, 0);
}

void PostProcess::Apply(ID3D11DeviceContext* context, ID3D11ShaderResourceView* hdr, ID3D11ShaderResourceView* depth,
	ID3D11RenderTargetView* backBuffer, const PostSettings& settings, const PostView* view, float frameSeconds)
{
	if (!m_ready) return;
	m_settings = &settings;
	m_depth = depth;
	m_haveView = false;
	if (view != nullptr) ComputeView(*view);
	m_time = std::fmod(m_time + frameSeconds, kTimeWrap); // R09: real frame time (grain moves at the display rate)

	// one triangle that covers the target, made in the vertex shader from SV_VertexID: no vertex buffer
	context->IASetInputLayout(nullptr);
	context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	context->VSSetShader(m_vs.Get(), nullptr, 0);
	context->PSSetConstantBuffers(SLOT_CB_POST, 1, m_cb.GetAddressOf());
	context->PSSetSamplers(SLOT_SAMP_POST, 1, m_linearClamp.GetAddressOf());
	context->OMSetDepthStencilState(nullptr, 0);
	context->RSSetState(nullptr);
	context->OMSetBlendState(nullptr, nullptr, 0xffffffff);
	context->OMSetRenderTargets(0, nullptr, nullptr); // the depth buffer leaves the output before it's read
	context->PSSetShaderResources(SLOT_TEX_POST_DEPTH, 1, &m_depth);

	// D-45: the echo goes first, so depth of field, bloom and the tone map treat it like the rest of the world
	if (view != nullptr && view->echo.strength > 0.0f) hdr = ApplyEdgeEcho(context, hdr, view->echo, frameSeconds);
	else m_echoValid = false;

	const bool cine = m_haveView && m_depth != nullptr;
	if (cine && (settings.dofOn || settings.shaftsOn))
	{
		const float hx = 1.0f / m_half.w, hy = 1.0f / m_half.h;
		Fullscreen(context, m_prepPs.Get(), m_half.rtv.Get(), m_half.w, m_half.h, 1.0f / m_width, 1.0f / m_height, 0, { hdr });
		if (settings.dofOn) Fullscreen(context, m_dofPs.Get(), m_dof.rtv.Get(), m_dof.w, m_dof.h, hx, hy, 0, { m_half.srv.Get() });
		if (settings.shaftsOn) Fullscreen(context, m_shaftsPs.Get(), m_shafts.rtv.Get(), m_shafts.w, m_shafts.h, hx, hy, 0, { m_half.srv.Get() });
	}

	if (settings.bloomOn)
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
		{ hdr, m_levels[0].srv.Get(), cine && settings.dofOn ? m_dof.srv.Get() : nullptr, cine && settings.shaftsOn ? m_shafts.srv.Get() : nullptr });

	// R09: leave nothing of the post behind for the next frame's scene passes (textures, the post constants,
	// the post sampler): the scene binds what it needs, nothing reads a stale slot
	ID3D11ShaderResourceView* nulls[SLOT_TEX_POST_DEPTH + 1] = {};
	context->PSSetShaderResources(0, SLOT_TEX_POST_DEPTH + 1, nulls);
	ID3D11Buffer* noCb = nullptr;
	context->PSSetConstantBuffers(SLOT_CB_POST, 1, &noCb);
	m_depth = nullptr;
	m_settings = nullptr;
}

ID3D11ShaderResourceView* PostProcess::ApplyEdgeEcho(ID3D11DeviceContext* context, ID3D11ShaderResourceView* hdr, const EdgeEcho& echo, float frameSeconds)
{
	// the per-1/60 s numbers become this frame's step (a 30 fps frame keeps less and drifts further)
	const float steps = std::clamp(frameSeconds / kEchoStepSeconds, 0.0f, echo.maxCatchUpSteps);
	m_echo = echo;
	m_echo.persistence = std::pow(echo.persistence, steps);
	m_echo.push = 1.0f - std::pow(1.0f - echo.push, steps);
	m_echoFirst = m_echoValid ? 0 : 1;
	const int write = 1 - m_echoRead;
	Target& history = m_echoHistory[write];
	Fullscreen(context, m_echoPs.Get(), history.rtv.Get(), history.w, history.h, 1.0f / m_width, 1.0f / m_height, 0,
		{ hdr, m_echoHistory[m_echoRead].srv.Get() });
	Fullscreen(context, m_echoMixPs.Get(), m_echoScene.rtv.Get(), m_echoScene.w, m_echoScene.h, 1.0f / m_width, 1.0f / m_height, 0,
		{ hdr, history.srv.Get() });
	m_echoRead = write;
	m_echoValid = true;
	m_echoFirst = 0;
	m_echo = EdgeEcho{}; // the later passes see strength 0 (they don't read it, but nothing stale is left)
	GpuProfiler::Get().Mark(context, "Edge echo");
	return m_echoScene.srv.Get();
}

void EdgeEcho::DrawTuningUI()
{
	ImGui::SliderFloat("Echo strength", &strength, 0.0f, 1.0f);
	ImGui::SliderFloat("Echo trail kept (per 1/60 s)", &persistence, 0.0f, 0.98f);
	ImGui::SliderFloat("Echo outward drift (per 1/60 s)", &push, 0.0f, 0.06f, "%.4f");
	ImGui::SliderFloat("Echo gusts", &wobble, 0.0f, 0.02f, "%.4f");
	ImGui::SliderFloat("Echo clear centre", &inner, 0.0f, 1.4f);
	ImGui::SliderFloat("Echo full from", &outer, 0.05f, 1.5f);
	ImGui::SliderFloat("Echo mix", &mix, 0.0f, 1.0f);
	ImGui::SliderFloat("Echo wind streaks", &streaks, 0.0f, 1.0f);
	ImGui::ColorEdit3("Echo tint", &tint.x, ImGuiColorEditFlags_Float | ImGuiColorEditFlags_HDR);
	if (ImGui::TreeNode("Echo rays and gusts"))
	{
		ImGui::SliderFloat("Rays around", &rayCount, 4.0f, 256.0f, "%.0f");
		ImGui::SliderFloat("Ray drift (rays/s)", &rayDrift, 0.0f, 10.0f);
		ImGui::SliderFloat("Ray contrast", &rayContrast, 0.0f, 5.0f);
		ImGui::SliderFloat("Ray cut", &rayCut, 0.0f, 1.0f);
		ImGui::SliderFloat("Fine rays weight", &rayDetail, 0.0f, 1.0f);
		ImGui::SliderFloat("Fine rays x", &rayDetailScale, 1.0f, 8.0f, "%.0f");
		ImGui::SliderFloat("Fine rays speed x", &rayDetailSpeed, 0.0f, 5.0f);
		ImGui::SliderFloat("Gust waves", &gustWaves, 0.0f, 32.0f, "%.0f");
		ImGui::SliderFloat("Gust speed (rad/s)", &gustSpeed, 0.0f, 10.0f);
		ImGui::SliderFloat("Second gust weight", &gustDetail, 0.0f, 1.0f);
		ImGui::SliderFloat("Second gust waves", &gustDetailWaves, 0.0f, 64.0f, "%.0f");
		ImGui::SliderFloat("Second gust speed (rad/s)", &gustDetailSpeed, 0.0f, 10.0f);
		ImGui::SliderFloat("Hitch catch-up (max steps)", &maxCatchUpSteps, 1.0f, 10.0f);
		ImGui::TreePop();
	}
	Validate(); // the whole-number counts snap while dragging, as the file would have them
}

void EdgeEcho::Validate()
{
	using SettingsClamp::Clamp;
	Clamp(strength, 0.0f, 1.0f);
	Clamp(persistence, 0.0f, 0.98f); // 1 would never fade: a frozen copy of the first frame
	Clamp(push, 0.0f, 0.06f);
	Clamp(wobble, 0.0f, 0.02f);
	Clamp(inner, 0.0f, 1.4f);
	Clamp(outer, 0.05f, 1.5f);
	if (outer <= inner) outer = inner + 0.05f; // smoothstep needs inner < outer
	Clamp(mix, 0.0f, 1.0f);
	Clamp(streaks, 0.0f, 1.0f);
	Clamp(tint, 0.0f, 4.0f);
	Clamp(rayCount, 4.0f, 256.0f); rayCount = std::round(rayCount);
	Clamp(rayDrift, 0.0f, 10.0f);
	Clamp(rayContrast, 0.0f, 5.0f);
	Clamp(rayCut, 0.0f, 1.0f);
	Clamp(rayDetail, 0.0f, 1.0f);
	Clamp(rayDetailScale, 1.0f, 8.0f); rayDetailScale = std::round(rayDetailScale);
	Clamp(rayDetailSpeed, 0.0f, 5.0f);
	Clamp(gustWaves, 0.0f, 32.0f); gustWaves = std::round(gustWaves);
	Clamp(gustSpeed, 0.0f, 10.0f);
	Clamp(gustDetail, 0.0f, 1.0f);
	Clamp(gustDetailWaves, 0.0f, 64.0f); gustDetailWaves = std::round(gustDetailWaves);
	Clamp(gustDetailSpeed, 0.0f, 10.0f);
	Clamp(maxCatchUpSteps, 1.0f, 10.0f);
}

void PostSettings::DrawTuningUI()
{
	ImGui::SliderFloat("Exposure (EV)", &exposureEV, -4.0f, 4.0f, "%.2f");
	int o = (int)op;
	ImGui::Combo("Tone map", &o, "Clamp (no tone map)\0ACES (Hill fit)\0Khronos PBR Neutral\0");
	op = (Operator)o;
	ImGui::TextDisabled("Clamp = what 8-bit did before: bright values clip to flat white");

	ImGui::SeparatorText("Bloom (R03)");
	ImGui::Checkbox("Bloom", &bloomOn);
	ImGui::SliderFloat("Bloom intensity", &bloomIntensity, 0.0f, 0.3f, "%.3f");
	ImGui::SliderFloat("Bloom threshold", &bloomThreshold, 0.0f, 4.0f);
	ImGui::SliderFloat("Bloom radius", &bloomRadius, 0.5f, 3.0f);

	ImGui::SeparatorText("Grade (R04)");
	ImGui::Checkbox("Grade", &gradeOn);
	ImGui::SliderFloat("Temperature", &temperature, -0.5f, 0.5f);
	ImGui::SliderFloat("Contrast", &contrast, 0.5f, 2.0f);
	ImGui::SliderFloat("Saturation", &saturation, 0.0f, 2.0f);
	ImGui::ColorEdit3("Shadow tint", &shadowTint.x, ImGuiColorEditFlags_Float | ImGuiColorEditFlags_HDR);
	ImGui::ColorEdit3("Highlight tint", &highlightTint.x, ImGuiColorEditFlags_Float | ImGuiColorEditFlags_HDR);
	ImGui::SliderFloat("Vignette", &vignette, 0.0f, 1.0f);

	ImGui::SeparatorText("Depth of field (R08)");
	ImGui::Checkbox("Depth of field", &dofOn);
	ImGui::SliderFloat("Sharp range past the fighters (m)", &focusRange, 0.0f, 40.0f);
	ImGui::SliderFloat("Blur grows over (m)", &farBlurDistance, 1.0f, 150.0f);
	ImGui::SliderFloat("Max blur (half-res px)", &maxBlurPx, 0.0f, 16.0f);

	ImGui::SeparatorText("Light shafts (R08)");
	ImGui::Checkbox("Light shafts", &shaftsOn);
	ImGui::SliderFloat("Shaft strength", &shaftIntensity, 0.0f, 2.0f);
	ImGui::SliderFloat("Shaft length (decay)", &shaftDecay, 0.85f, 0.995f, "%.3f");
	ImGui::SliderFloat("Shaft reach", &shaftDensity, 0.1f, 1.5f);
	ImGui::SliderFloat("Shaft source brightness", &shaftThreshold, 0.0f, 4.0f);
	ImGui::SliderFloat("Shaft source distance (m)", &shaftSourceDepth, 5.0f, 300.0f);
	ImGui::ColorEdit3("Shaft colour", &shaftColor.x, ImGuiColorEditFlags_Float | ImGuiColorEditFlags_HDR);

	ImGui::SeparatorText("Lens & film (R08)");
	ImGui::SliderFloat("Film grain", &grain, 0.0f, 0.15f, "%.3f");
	ImGui::SliderFloat("Colour fringing", &chroma, 0.0f, 2.0f);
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
	ImGui::TextDisabled("sun on screen: %.2f, %.2f  (shaft strength %.2f)", m_sunUv[0], m_sunUv[1], m_sunVisible);
	ImGui::SeparatorText("GPU time per pass");
	GpuProfiler::Get().DrawUI();
}

void PostSettings::Validate()
{
	using SettingsClamp::Clamp;
	Clamp(exposureEV, -4.0f, 4.0f);
	int o = (int)op; // the enum goes through an int to be clamped
	Clamp(o, 0, 2);
	op = (Operator)o;
	Clamp(bloomIntensity, 0.0f, 0.3f);
	Clamp(bloomThreshold, 0.0f, 4.0f);
	Clamp(bloomRadius, 0.5f, 3.0f);
	Clamp(temperature, -0.5f, 0.5f);
	Clamp(contrast, 0.5f, 2.0f);
	Clamp(saturation, 0.0f, 2.0f);
	Clamp(shadowTint, 0.0f, 4.0f);
	Clamp(highlightTint, 0.0f, 4.0f);
	Clamp(vignette, 0.0f, 1.0f);
	Clamp(focusRange, 0.0f, 40.0f);
	Clamp(farBlurDistance, 1.0f, 150.0f);
	Clamp(maxBlurPx, 0.0f, 16.0f);
	Clamp(shaftIntensity, 0.0f, 2.0f);
	Clamp(shaftDecay, 0.85f, 0.995f);
	Clamp(shaftDensity, 0.1f, 1.5f);
	Clamp(shaftThreshold, 0.0f, 4.0f);
	Clamp(shaftSourceDepth, 5.0f, 300.0f);
	Clamp(shaftColor, 0.0f, 8.0f);
	Clamp(grain, 0.0f, 0.15f);
	Clamp(chroma, 0.0f, 2.0f);
}
