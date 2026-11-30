#include "ModelPreview.h"
#include "../Engine/Component/AnimationTimelineTrack.h"
#include "../Engine/Component/Animator.h"
#include "../Engine/Component/CameraComponent.h"
#include "../Engine/Component/MeshRenderer.h"
#include "../Engine/Component/Skeleton.h"
#include "../Engine/Core/MaterialFile.h"
#include "../Engine/Core/Renderer.h"
#include "../Engine/Core/ResourceManager.h"
#include "../Engine/Library/imgui/imgui.h"
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <filesystem>

using namespace DirectX;

namespace
{
	// the viewport's own look: a neutral studio light, no fog / depth of field / light shafts (Editor/Assets/)
	const char* kLookName = "viewport";
	constexpr float kFovDegrees = 35.0f;       // a long lens: little perspective distortion on a character
	constexpr float kOrbitDegreesPerPixel = 0.35f;
	constexpr float kZoomStep = 0.88f;          // per wheel notch
	constexpr float kMinDistance = 0.3f, kMaxDistance = 200.0f;
	constexpr float kFrameMargin = 1.6f;        // room around the body when it is framed
	constexpr float kFloorSize = 8.0f;          // metres
	constexpr float kGridStep = 0.5f;           // metres between grid lines
	// linear HDR values: the tone map + display gamma brighten them a lot (0.05 reads as a quiet grey)
	constexpr XMFLOAT4 kGridColor{ 0.035f, 0.037f, 0.045f, 1.0f };
	constexpr XMFLOAT4 kGridAxisColor{ 0.09f, 0.09f, 0.11f, 1.0f };
	constexpr XMFLOAT4 kColliderColor{ 0.05f, 0.75f, 0.22f, 1.0f };
	constexpr XMFLOAT4 kColliderSelected{ 1.0f, 0.22f, 0.04f, 1.0f };
	constexpr XMFLOAT4 kAttackColor{ 0.95f, 0.75f, 0.10f, 1.0f }; // what hits, apart from where it gets hit
	constexpr XMFLOAT4 kColliderOff{ 0.32f, 0.36f, 0.34f, 1.0f };  // off until a Task turns it on: present, not loud
	constexpr XMFLOAT4 kReachColor{ 0.10f, 0.55f, 0.95f, 1.0f };    // the tracking reach: not a box colour
	constexpr int kReachSegments = 72;
	// the stand-in target at the reach: about the player's size, so a reach reads as "the player stands here"
	constexpr float kTargetRadius = 0.35f, kTargetHeight = 1.8f;

	bool Exists(const std::string& path)
	{
		std::error_code ec;
		return !path.empty() && std::filesystem::is_regular_file(path, ec);
	}

	std::unique_ptr<GameObject> MakeFloor(ID3D11Device* device)
	{
		auto floor = std::make_unique<GameObject>();
		MeshRenderer* mesh = floor->AddComponent<MeshRenderer>();
		const XMFLOAT4 color{ 0.10f, 0.105f, 0.12f, 1.0f }; // a dark stage: the model reads against it
		const float h = 0.5f;
		VERTEX quad[4] = {
			{ {-h, 0.0f, -h}, {0.0f, 1.0f}, color, {0.0f, 1.0f, 0.0f}, {0,0,0,0}, {0,0,0,0} },
			{ { h, 0.0f, -h}, {1.0f, 1.0f}, color, {0.0f, 1.0f, 0.0f}, {0,0,0,0}, {0,0,0,0} },
			{ { h, 0.0f,  h}, {1.0f, 0.0f}, color, {0.0f, 1.0f, 0.0f}, {0,0,0,0}, {0,0,0,0} },
			{ {-h, 0.0f,  h}, {0.0f, 0.0f}, color, {0.0f, 1.0f, 0.0f}, {0,0,0,0}, {0,0,0,0} },
		};
		UINT idx[12] = { 0, 1, 2, 0, 2, 3, 0, 2, 1, 0, 3, 2 }; // both faces: the camera may orbit below the stage
		mesh->SetGeometry(quad, 4, idx, 12);
		floor->Init(device);
		mesh->GetMaterial().Create(device, L"Engine/Shader/DefaultVertexShader.hlsl", L"Engine/Shader/LitDefaultPS.hlsl");
		mesh->GetMaterial().SetSpecularIntensity(0.0f);
		mesh->SetCastShadows(false);
		floor->transform->SetScale(kFloorSize, 1.0f, kFloorSize);
		return floor;
	}
}

void ModelPreview::Init(ID3D11Device* device, ID3D11DeviceContext* context, Renderer* renderer)
{
	m_device = device;
	m_context = context;
	m_renderer = renderer;
	m_floor = MakeFloor(device);
	m_cameraObject = std::make_unique<GameObject>();
	m_camera = m_cameraObject->AddComponent<CameraComponent>();
	m_camera->SetFov(kFovDegrees);
	m_lines.Init(device, L"Engine/Shader/");
}

std::vector<std::string> ModelPreview::Bones(const std::string& modelFile)
{
	std::vector<std::string> names;
	if (!Exists(modelFile)) return names;
	const MeshData* mesh = ResourceManager::GetInstance().LoadModel(modelFile);
	if (mesh == nullptr) return names;
	for (const auto& [name, bone] : mesh->boneDictionary) names.push_back(name);
	std::sort(names.begin(), names.end());
	return names;
}

void ModelPreview::SetModel(const std::string& modelFile, const std::string& materialFile, float scale)
{
	if (modelFile == m_modelFile && materialFile == m_materialFile && scale == m_scale && (m_body || !m_status.empty())) return;
	m_modelFile = modelFile;
	m_materialFile = materialFile;
	m_scale = scale;
	Rebuild();
}

void ModelPreview::Rebuild()
{
	m_body.reset();
	m_status.clear();
	const std::string clip = m_clipFile;
	m_clipFile.clear();
	if (m_modelFile.empty()) { m_status = "No model selected"; return; }
	// checked here: the engine's loader answers a missing file with a message box, which would stop the editor
	if (!Exists(m_modelFile)) { m_status = "Model file not found: " + m_modelFile; return; }
	if (!m_materialFile.empty() && !Exists(m_materialFile)) { m_status = "Material file not found: " + m_materialFile; return; }

	auto body = std::make_unique<Body>();
	// the Player's component order: the mesh first, the skeleton reads it, the animator poses the skeleton
	body->mesh = body->AddComponent<MeshRenderer>();
	body->skeleton = body->AddComponent<Skeleton>();
	body->animator = body->AddComponent<Animator>();
	body->mesh->Load(m_modelFile, "");
	const MeshData* data = body->mesh->GetMeshData();
	if (data == nullptr) { m_status = "The model could not be read"; return; }
	const bool skinned = !data->boneDictionary.empty();
	MaterialSet& set = ResourceManager::GetInstance().GetMaterialSet(m_materialFile);
	if (!set.file.materialIdMap.empty()) body->mesh->SplitIntoSlots(set.file.materialIdMap, set.file.SlotCount());
	body->Init(m_device);
	ApplyMaterialSet(m_device, *body->mesh, set, skinned ? L"Engine/Shader/SkinnedVertexShader.hlsl" : L"Engine/Shader/DefaultVertexShader.hlsl");
	body->skeleton->BindMesh(data);
	body->transform->SetScale(m_scale, m_scale, m_scale);
	body->transform->SetPosition(0.0f, 0.0f, 0.0f);
	m_body = std::move(body);
	SetClip(clip);
	m_needFrame = true;
}

void ModelPreview::SetClip(const std::string& clipFile)
{
	if (clipFile == m_clipFile || !m_body) return;
	m_clipFile = clipFile;
	m_clipKey.clear();
	if (clipFile.empty() || !Exists(clipFile))
	{
		m_body->skeleton->ComputePose(); // the bind pose
		return;
	}
	// a key per (model, clip): two actors may name different clips "idle", and the cache is global by name
	m_clipKey = "editor|" + m_modelFile + "|" + clipFile;
	ResourceManager& rm = ResourceManager::GetInstance();
	if (!rm.LoadAnimation(clipFile, m_clipKey, m_modelFile)) { m_clipKey.clear(); return; }
	m_body->animator->SetCurrentAnimation(rm.GetAnimationData(m_clipKey.c_str()));
	m_body->Update(0.0f); // the first pose now: framing reads it
	m_needFrame = true;
}

void ModelPreview::ShowTimeline(const std::vector<TimelineClip>& clips, float frame)
{
	if (!m_body) return;
	m_clipFile.clear(); // no looping clip: Tick leaves the pose alone
	m_clipKey.clear();
	ResourceManager& rm = ResourceManager::GetInstance();
	AnimationTimelineTrack track(m_body->animator);
	for (const TimelineClip& c : clips)
	{
		if (!Exists(c.file)) continue;
		// the same key rule as SetClip: the frames are baked against this model
		const std::string key = "editor|" + m_modelFile + "|" + c.file;
		if (!rm.LoadAnimation(c.file, key, m_modelFile)) continue;
		track.AddClip(&rm.GetAnimationData(key.c_str()), c.start, c.clipIn, c.clipOut);
	}
	if (track.GetClips().empty()) { m_body->skeleton->ComputePose(); return; } // the bind pose
	track.UpdateAt(frame);
}

void ModelPreview::Tick(float seconds)
{
	if (m_body && !m_clipKey.empty()) m_body->Update(seconds); // the animator loops the clip on its own time
}

void ModelPreview::Frame()
{
	m_needFrame = false;
	if (!m_body) return;
	// the shown pose's bones (world space) give the body's extent; a model with no bones uses its vertices
	XMFLOAT3 lo{ FLT_MAX, FLT_MAX, FLT_MAX }, hi{ -FLT_MAX, -FLT_MAX, -FLT_MAX };
	auto grow = [&](XMVECTOR p)
	{
		XMFLOAT3 f;
		XMStoreFloat3(&f, p);
		lo = { (std::min)(lo.x, f.x), (std::min)(lo.y, f.y), (std::min)(lo.z, f.z) };
		hi = { (std::max)(hi.x, f.x), (std::max)(hi.y, f.y), (std::max)(hi.z, f.z) };
	};
	const MeshData* data = m_body->mesh->GetMeshData();
	if (!m_clipKey.empty() && data != nullptr)
		for (const auto& [name, bone] : data->boneDictionary) grow(m_body->skeleton->GetBoneWorldTransform(name).r[3]);
	if (lo.x > hi.x || (hi.y - lo.y) < 1e-4f)
	{
		lo = { FLT_MAX, FLT_MAX, FLT_MAX }; hi = { -FLT_MAX, -FLT_MAX, -FLT_MAX };
		const XMMATRIX world = m_body->transform->GetWorldMatrix();
		if (data != nullptr) for (const VERTEX& v : data->vertices) grow(XMVector3Transform(XMLoadFloat3(&v.position), world));
	}
	if (lo.x > hi.x) return;
	const float radius = 0.5f * std::sqrt((hi.x - lo.x) * (hi.x - lo.x) + (hi.y - lo.y) * (hi.y - lo.y) + (hi.z - lo.z) * (hi.z - lo.z));
	m_target = { (lo.x + hi.x) * 0.5f, (lo.y + hi.y) * 0.5f, (lo.z + hi.z) * 0.5f };
	m_distance = std::clamp(radius * kFrameMargin / std::tan(XMConvertToRadians(kFovDegrees) * 0.5f), kMinDistance, kMaxDistance);
}

void ModelPreview::DrawGrid()
{
	const float h = kFloorSize * 0.5f;
	const int steps = (int)(kFloorSize / kGridStep);
	for (int i = 0; i <= steps; ++i)
	{
		const float t = -h + i * kGridStep;
		const XMFLOAT4& c = std::fabs(t) < 1e-4f ? kGridAxisColor : kGridColor;
		const float y = 0.002f; // just above the floor: no depth fight
		m_lines.AddLine({ t, y, -h }, { t, y, h }, c);
		m_lines.AddLine({ -h, y, t }, { h, y, t }, c);
	}
}

void ModelPreview::DrawColliders()
{
	if (!m_body) return;
	for (const ColliderShape& c : m_colliders)
	{
		const XMFLOAT4& color = c.selected ? kColliderSelected : !c.enabled ? kColliderOff : c.attack ? kAttackColor : kColliderColor;
		if (!c.bone2.empty())
		{
			XMFLOAT3 p;
			XMStoreFloat3(&p, (m_body->skeleton->GetBoneWorldTransform(c.bone).r[3] + m_body->skeleton->GetBoneWorldTransform(c.bone2).r[3]) * 0.5f);
			m_lines.DrawSphere(p, c.radius, color);
			continue;
		}
		if (c.onLimb)
		{
			// ActorBody::PlaceOnLimb: from the joint along from -> joint, between back and reach (world metres)
			const XMVECTOR from = m_body->skeleton->GetBoneWorldTransform(c.bone).r[3];
			const XMVECTOR joint = m_body->skeleton->GetBoneWorldTransform(c.joint).r[3];
			XMVECTOR dir = joint - from;
			if (XMVectorGetX(XMVector3LengthSq(dir)) < 1e-8f) dir = XMVectorSet(0.0f, 0.0f, 1.0f, 0.0f);
			dir = XMVector3Normalize(dir);
			if (!c.capsule)
			{
				// a sphere on a limb sits at the reach point (ActorBody::PlaceOnLimb)
				XMFLOAT3 p;
				XMStoreFloat3(&p, joint + dir * c.reach);
				m_lines.DrawSphere(p, c.radius, color);
				continue;
			}
			XMFLOAT3 a, b;
			XMStoreFloat3(&a, joint + dir * c.back);
			XMStoreFloat3(&b, joint + dir * c.reach);
			m_lines.DrawCapsule(a, b, c.radius, color);
			continue;
		}
		// the game's bone rule (Enemy::m_hurtboxDefs): offset in bone space, capsule along the bone's Y
		const XMMATRIX bone = m_body->skeleton->GetBoneWorldTransform(c.bone);
		const XMVECTOR center = XMVector3Transform(XMLoadFloat3(&c.offset), bone);
		XMFLOAT3 p;
		XMStoreFloat3(&p, center);
		if (!c.capsule) { m_lines.DrawSphere(p, c.radius, color); continue; }
		const XMVECTOR axis = XMVector3Normalize(bone.r[1]);
		XMFLOAT3 a, b;
		XMStoreFloat3(&a, center - axis * c.halfHeight);
		XMStoreFloat3(&b, center + axis * c.halfHeight);
		m_lines.DrawCapsule(a, b, c.radius, color);
	}
}

void ModelPreview::DrawReach()
{
	if (!m_body || m_reach <= 0.0f) return;
	const XMFLOAT3 at = m_body->transform->GetPosition();
	const float y = 0.004f; // above the grid
	for (int i = 0; i < kReachSegments; ++i)
	{
		const float a = XM_2PI * i / kReachSegments, b = XM_2PI * (i + 1) / kReachSegments;
		m_lines.AddLine({ at.x + m_reach * std::sin(a), y, at.z + m_reach * std::cos(a) }, { at.x + m_reach * std::sin(b), y, at.z + m_reach * std::cos(b) }, kReachColor);
	}
	m_lines.AddLine({ at.x, y, at.z }, { at.x, y, at.z + m_reach }, kReachColor);
	m_lines.DrawCapsule({ at.x, kTargetRadius, at.z + m_reach }, { at.x, kTargetHeight - kTargetRadius, at.z + m_reach }, kTargetRadius, kReachColor);
}

void ModelPreview::Draw(float x, float y, float width, float height, bool mouseOver)
{
	if (width < 8.0f || height < 8.0f) return;
	if (m_needFrame) Frame();

	ImGuiIO& io = ImGui::GetIO();
	if (mouseOver)
	{
		if (ImGui::IsMouseDragging(ImGuiMouseButton_Left) || ImGui::IsMouseDragging(ImGuiMouseButton_Right))
		{
			m_yaw += io.MouseDelta.x * kOrbitDegreesPerPixel;
			m_pitch = std::clamp(m_pitch + io.MouseDelta.y * kOrbitDegreesPerPixel, -10.0f, 85.0f);
		}
		if (io.MouseWheel != 0.0f) m_distance = std::clamp(m_distance * std::pow(kZoomStep, io.MouseWheel), kMinDistance, kMaxDistance);
		if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) m_needFrame = true;
	}
	const float yaw = XMConvertToRadians(m_yaw), pitch = XMConvertToRadians(m_pitch);
	const XMFLOAT3 eye{ m_target.x + m_distance * std::cos(pitch) * std::sin(yaw), m_target.y + m_distance * std::sin(pitch),
		m_target.z + m_distance * std::cos(pitch) * std::cos(yaw) };
	m_cameraObject->transform->SetPosition(eye.x, eye.y, eye.z);
	m_camera->SetLookAt(m_target);

	// draw into the panel's rectangle only; the shadow pass saves and restores this viewport
	D3D11_VIEWPORT vp{ x, y, width, height, 0.0f, 1.0f };
	m_context->RSSetViewports(1, &vp);
	FrameView view;
	view.view = m_camera->GetShaderViewMatrix();
	view.projection = m_camera->GetProjectionMatrix((UINT)width, (UINT)height);
	view.cameraPos = eye;
	view.nearZ = m_camera->GetNearZ();
	view.farZ = m_camera->GetFarZ();
	view.look = &m_renderer->Look(kLookName);
	view.hasFocus = m_body != nullptr; // the shadow box follows the body
	view.focusPoint = m_target;
	view.shadowCenter = { m_target.x, 0.0f, m_target.z };
	std::vector<GameObject*> casters;
	if (m_body) casters.push_back(m_body.get());
	m_renderer->BeginView(view, casters);
	m_renderer->DrawObject(m_floor.get());
	if (m_body) m_renderer->DrawObject(m_body.get());
	DrawGrid();
	DrawColliders();
	DrawReach();
	m_renderer->UpdateObject(m_context, XMMatrixIdentity()); // the lines are in world space
	m_lines.Flush(m_context);
	m_renderer->EndView();
}
