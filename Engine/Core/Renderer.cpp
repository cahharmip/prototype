#include "Renderer.h"
#include "GameObject.h"
#include "Skybox.h"
#include "GpuProfiler.h"
#include "../Component/MeshRenderer.h"
#include "../Component/Transform.h"
#include "../Shader/ShaderSlots.hlsli"
#include "../Library/imgui/imgui.h"
#include <filesystem>

using namespace DirectX;

namespace
{
	constexpr float kSkyboxScale = 500.0f; // the sky cube's size around the camera (inside the far plane)
}

bool Renderer::Init(ID3D11Device* device, ID3D11DeviceContext* context, UINT width, UINT height, UINT depthSamples)
{
	m_device = device;
	m_context = context;
	CD3D11_BUFFER_DESC frameDesc(sizeof(FrameBufferData), D3D11_BIND_CONSTANT_BUFFER);
	CD3D11_BUFFER_DESC objectDesc(sizeof(ObjectBufferData), D3D11_BIND_CONSTANT_BUFFER);
	if (FAILED(device->CreateBuffer(&frameDesc, nullptr, &m_frameBuffer)) ||
		FAILED(device->CreateBuffer(&objectDesc, nullptr, &m_objectBuffer)))
	{
		MessageBox(nullptr, L"Renderer: CreateBuffer (frame / object) failed", L"Error", MB_OK);
		return false;
	}
	if (!m_shadow.Init(device)) { MessageBox(nullptr, L"Renderer: shadow map failed", L"Error", MB_OK); return false; }
	if (!m_post.Init(device, width, height, depthSamples)) return false;
	return true;
}

bool Renderer::Resize(UINT width, UINT height)
{
	return m_post.Resize(m_device, width, height);
}

// ---------------- look profiles ----------------

LookProfile& Renderer::Look(const std::string& name)
{
	auto it = m_looks.find(name);
	if (it != m_looks.end()) return it->second;
	LookProfile& look = m_looks[name];
	look.Load(m_lookFolder + name + ".look.json"); // missing file = the code defaults (the dusk look)
	return look;
}

bool Renderer::SaveLook(const std::string& name)
{
	auto it = m_looks.find(name);
	return it != m_looks.end() && it->second.Save(m_lookFolder + name + ".look.json");
}

bool Renderer::ReloadLook(const std::string& name)
{
	LookProfile fresh;
	if (!fresh.Load(m_lookFolder + name + ".look.json")) return false; // missing / broken: keep the edits
	Look(name) = fresh;
	return true;
}

bool Renderer::LoadPresetInto(const std::string& name, const std::string& presetFile)
{
	LookProfile preset; // a fresh profile: keys the preset doesn't list are the defaults, not the old values
	if (!preset.Load(m_lookFolder + "presets/" + presetFile)) return false;
	Look(name) = preset;
	return true;
}

std::vector<std::string> Renderer::ListPresets() const
{
	std::vector<std::string> names;
	std::error_code ec;
	for (const auto& e : std::filesystem::directory_iterator(m_lookFolder + "presets", ec))
		if (e.path().extension() == ".json") names.push_back(e.path().filename().string());
	return names;
}

// ---------------- one view ----------------

void Renderer::UploadFrame(const FrameView& v, const LookProfile& L, XMMATRIX shaderView, XMMATRIX shaderProjection,
	XMFLOAT3 cameraPos, bool cameraPass)
{
	FrameBufferData f = {};
	XMStoreFloat4x4(&f.view, shaderView);
	XMStoreFloat4x4(&f.projection, shaderProjection);
	f.lightDir = L.SunDirection();
	f.saturation = v.saturation;
	f.lightColor = { L.sunColor.x * L.sunIntensity, L.sunColor.y * L.sunIntensity, L.sunColor.z * L.sunIntensity, 1.0f };
	f.ambientColor = { L.ambient.x, L.ambient.y, L.ambient.z, 1.0f };
	f.cameraPos = cameraPos;
	f.debugView = cameraPass ? m_materialDebugView : 0;
	const float h = L.hemiStrength, fs = L.fillStrength;
	f.skyColor = { L.skyColor.x * h, L.skyColor.y * h, L.skyColor.z * h, 1.0f };
	f.groundColor = { L.groundColor.x * h, L.groundColor.y * h, L.groundColor.z * h, 1.0f };
	f.fillDir = L.FillDirection();
	f.envStrength = v.sky != nullptr ? L.envStrength : 0.0f;
	f.fillColor = { L.fillColor.x * fs, L.fillColor.y * fs, L.fillColor.z * fs, 1.0f };
	if (L.fogOn)
	{
		f.fogColorDensity = { L.fogColor.x, L.fogColor.y, L.fogColor.z, L.fogDensity };
		f.fogSunColorFalloff = { L.fogSunColor.x, L.fogSunColor.y, L.fogSunColor.z, L.fogFalloff };
		f.fogParams = { L.fogStart, L.fogMaxOpacity, L.fogSunPower, 0.0f };
	}
	m_context->UpdateSubresource(m_frameBuffer.Get(), 0, nullptr, &f, 0, 0);
	m_context->VSSetConstantBuffers(SLOT_CB_FRAME, 1, m_frameBuffer.GetAddressOf());
	m_context->PSSetConstantBuffers(SLOT_CB_FRAME, 1, m_frameBuffer.GetAddressOf());
}

void Renderer::BeginView(const FrameView& v, const std::vector<GameObject*>& shadowCasters)
{
	if (v.look == nullptr && !m_saidNoLook)
	{
		Debug::Log(L"Renderer::BeginView: a view without a look profile: the default look is used\n");
		m_saidNoLook = true;
	}
	const LookProfile& L = v.look ? *v.look : m_defaultLook;

	// 1. the shadow map, from the sun, centred on the subject. No subject or shadows off = explicitly NONE, so a
	//    previous scene's shadow settings can never leak into this one.
	if (L.shadow.enabled && v.hasFocus)
	{
		m_shadow.Setup(v.shadowCenter, L.SunDirection(), L.shadow);
		UploadFrame(v, L, m_shadow.GetShaderView(), m_shadow.GetShaderProjection(), {}, false);
		m_shadow.Begin(m_context);
		for (GameObject* caster : shadowCasters)
		{
			if (caster == nullptr) continue;
			if (MeshRenderer* mesh = caster->GetComponent<MeshRenderer>())
			{
				UpdateObject(m_context, caster->transform->GetWorldMatrix());
				mesh->Draw(m_context, RenderPass::ShadowDepth);
			}
		}
		m_shadow.End(m_context);
		m_shadow.Bind(m_context, L.shadow);
	}
	else m_shadow.BindNone(m_context);
	GpuProfiler::Get().Mark(m_context, "Clear + shadow map");

	// 2. the camera's frame constants (lights, fog, per-view settings)
	UploadFrame(v, L, v.view, v.projection, v.cameraPos, true);

	// 3. the sky: drawn first (no depth write), then bound for the lit materials' reflections
	ID3D11ShaderResourceView* none = nullptr;
	if (v.sky)
	{
		UpdateObject(m_context, XMMatrixScaling(kSkyboxScale, kSkyboxScale, kSkyboxScale) *
			XMMatrixTranslation(v.cameraPos.x, v.cameraPos.y, v.cameraPos.z)); // follows the camera, never rotates
		v.sky->Draw(m_context);
		v.sky->GetCubemap().Bind(m_context, SLOT_TEX_ENV);
	}
	else m_context->PSSetShaderResources(SLOT_TEX_ENV, 1, &none);

	// 4. what the post passes will need from this view
	m_frameLook = &L;
	m_havePostView = true;
	XMStoreFloat4x4(&m_postView.viewProjCpu, XMMatrixTranspose(v.view) * XMMatrixTranspose(v.projection));
	m_postView.cameraPos = v.cameraPos;
	m_postView.lightDir = L.SunDirection();
	m_postView.nearZ = v.nearZ;
	m_postView.farZ = v.farZ;
	m_postView.hasFocus = v.hasFocus;
	m_postView.focusPoint = v.focusPoint;
	m_postView.echo = v.echo;
}

void Renderer::DrawObject(GameObject* object)
{
	if (object == nullptr) return;
	MeshRenderer* mesh = object->GetComponent<MeshRenderer>();
	UpdateObject(m_context, object->transform->GetWorldMatrix(), mesh != nullptr ? mesh->GetFade() : 1.0f);
	if (mesh != nullptr) mesh->Draw(m_context, RenderPass::Main);
}

void Renderer::UpdateObject(ID3D11DeviceContext* context, XMMATRIX world, float fade)
{
	ObjectBufferData data = {};
	XMStoreFloat4x4(&data.world, XMMatrixTranspose(world));
	data.fade = fade;
	context->UpdateSubresource(m_objectBuffer.Get(), 0, nullptr, &data, 0, 0);
	context->VSSetConstantBuffers(SLOT_CB_OBJECT, 1, m_objectBuffer.GetAddressOf());
	context->PSSetConstantBuffers(SLOT_CB_OBJECT, 1, m_objectBuffer.GetAddressOf()); // R11b: the fade is read per pixel
}

void Renderer::EndView()
{
	GpuProfiler::Get().Mark(m_context, "Scene (sky, meshes, particles)");
}

void Renderer::FinishFrame(ID3D11ShaderResourceView* hdr, ID3D11ShaderResourceView* depth, ID3D11RenderTargetView* backBuffer,
	float frameSeconds)
{
	static const PostSettings kNoView{}; // a frame with no scene view: the default post, no depth effects
	m_post.Apply(m_context, hdr, depth, backBuffer, m_frameLook ? m_frameLook->post : kNoView,
		m_havePostView ? &m_postView : nullptr, frameSeconds);
	m_frameLook = nullptr; // set again by next frame's view
	m_havePostView = false;
}

void Renderer::DrawRenderDebugUI()
{
	m_post.DrawRenderDebugUI();
	ImGui::Combo("Material view", &m_materialDebugView,
		"Lit (normal)\0Normals\0Roughness (dark = glossy)\0Reflectance F0\0Diffuse only\0Sun highlight only\0Sky reflection only\0Rim only\0"
		"Shading model (grey default, orange skin, blue metal)\0");
	if (ImGui::TreeNode("Shadow map texture (red = depth from the sun)"))
	{
		ImGui::Image((ImTextureID)(intptr_t)m_shadow.GetSrv(), ImVec2(256, 256));
		ImGui::TreePop();
	}
}
