#include "Arena.h"
#include "../../Engine/Core/MaterialFile.h"
#include "../../Engine/Core/ResourceManager.h"
#include "../../Engine/Library/imgui/imgui.h"
#include "ArenaParts.h"

void Arena::Init(ID3D11Device* device)
{
	m_mesh = AddComponent<MeshRenderer>();

	// The converted file, not the FBX: importing it + baking the ~800 pieces took 13 s, the .model reads in ~0.05 s.
	// Made by asset_pipeline_playground/convert_arena.bat (it also packs the textures in): run it again if the FBX changes.
	if (!m_mesh->Load("Game/Assets/Model/arena_model.model", ""))
	{
		MessageBox(nullptr, L"Arena: Model Load failed", L"Error", MB_OK);
	}

	HideParts(); // before Init: Init uploads the index order, BuildCollision reads the same trimmed data
	GameObject::Init(device);

	// R09: the material (shading model + parameters) from its file
	m_materials = &ResourceManager::GetInstance().GetMaterialSet(m_materialPath); // missing file = one default slot
	ApplyMaterialSet(device, *m_mesh, *m_materials, L"Engine/Shader/DefaultVertexShader.hlsl");
	// R02: the arena receives shadows but casts none: its roof ring would put the whole fight in shade, and the
	// map only covers the fighters' area anyway (fighting-game arenas: only the characters cast in real time)
	m_mesh->SetCastShadows(false);

	transform->SetScale(m_scale, m_scale, m_scale);
	transform->SetPosition(0.0f, m_height, 0.0f);
	transform->SetRotation(0.0f, m_yaw, 0.0f);

	SetName(L"Arena");
	BuildCollision();
}

void Arena::HideParts()
{
	std::vector<ArenaHiddenPart> parts;
	if (const std::vector<std::string> problems = LoadArenaHiddenParts(m_partsPath, parts); !problems.empty())
	{
		std::wstring msg = L"ARENA PARTS REFUSED " + Debug::ToWideString(m_partsPath.c_str()) + L" (" + std::to_wstring(problems.size()) +
			L" problems, no part is hidden):\n";
		for (const std::string& p : problems) msg += L"  - " + Debug::ToWideString(p.c_str()) + L"\n";
		Debug::Log(msg);
		return;
	}
	for (const ArenaHiddenPart& part : parts)
	{
		const std::wstring name = L"\"" + Debug::ToWideString(part.name.c_str()) + L"\"";
		const MeshRenderer::TrimResult r = m_mesh->RemoveTrianglesInside(part.boxMinCm, part.boxMaxCm);
		if (r.alreadyApplied) Debug::Log(L"Arena: hidden part " + name + L" already applied (cached model)\n");
		// the box meets nothing: the model or the file changed, and the part the Director removed may be back
		else if (r.dropped == 0) Debug::Log(L"ARENA PART STALE " + name + L": its box holds no triangle of the model, nothing hidden (fix "
			+ Debug::ToWideString(m_partsPath.c_str()) + L")\n");
		else Debug::Log(L"Arena: hidden part " + name + L": " + std::to_wstring(r.dropped) + L" triangles\n");
	}
}

void Arena::BuildCollision()
{
	const MeshData* data = m_mesh->GetMeshData();
	if (data == nullptr) return;
	m_collision.Build(*data, transform->GetWorldMatrix(), m_collisionRadius, m_collisionHeight, m_collisionCell);
	Debug::Log(L"Arena collision: " + std::to_wstring(m_collision.TriangleCount()) + L" triangles\n");
}

void Arena::DrawTuningUI()
{
	bool changed = false, released = false;
	changed |= ImGui::SliderFloat("Arena scale", &m_scale, 0.001f, 0.02f, "%.4f");
	released |= ImGui::IsItemDeactivatedAfterEdit();
	changed |= ImGui::SliderFloat("Arena height", &m_height, -10.0f, 10.0f);
	released |= ImGui::IsItemDeactivatedAfterEdit();
	changed |= ImGui::SliderFloat("Arena yaw", &m_yaw, -180.0f, 180.0f);
	released |= ImGui::IsItemDeactivatedAfterEdit();
	if (released) BuildCollision(); // R11b: once, when the drag ends (it takes a moment), not every frame of it
	if (changed)
	{
		transform->SetScale(m_scale, m_scale, m_scale);
		transform->SetPosition(0.0f, m_height, 0.0f);
		transform->SetRotation(0.0f, m_yaw, 0.0f);
	}
	ImGui::Text("(paste the values you like back into Arena.h)");
}