#include "Arena.h"
#include "../../Engine/Core/MaterialFile.h"
#include "../../Engine/Core/ResourceManager.h"
#include "../../Engine/Library/imgui/imgui.h"
#include "../../Engine/Library/nlohmann/json.hpp"
#include <fstream>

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
	using nlohmann::json;
	struct Part { std::string name; DirectX::XMFLOAT3 lo, hi; };
	std::vector<Part> parts;
	std::vector<std::string> problems;
	json j;
	if (std::ifstream in(m_partsPath); !in) problems.push_back("cannot open the file");
	else if (j = json::parse(in, nullptr, false); j.is_discarded() || !j.is_object()) problems.push_back("not a valid JSON object");
	else
	{
		for (auto it = j.begin(); it != j.end(); ++it)
			if (it.key() != "hiddenParts") problems.push_back("unknown key \"" + it.key() + "\"");
		auto list = j.find("hiddenParts");
		if (list == j.end() || !list->is_array()) problems.push_back("hiddenParts must be a list");
		else for (size_t i = 0; i < list->size(); ++i)
		{
			const json& e = (*list)[i];
			const std::string where = "hiddenParts[" + std::to_string(i) + "]";
			if (!e.is_object()) { problems.push_back(where + " must be an object"); continue; }
			for (auto it = e.begin(); it != e.end(); ++it)
				if (it.key() != "name" && it.key() != "boxMinCm" && it.key() != "boxMaxCm") problems.push_back(where + ": unknown key \"" + it.key() + "\"");
			Part part;
			if (auto n = e.find("name"); n == e.end() || !n->is_string() || n->get<std::string>().empty()) problems.push_back(where + ".name must be a text");
			else part.name = n->get<std::string>();
			// model cm: the .model's own space (the FBX is in cm), so the box stays on the part when Arena scale is tuned
			auto vec = [&](const char* key, DirectX::XMFLOAT3& v)
			{
				auto a = e.find(key);
				if (a == e.end() || !a->is_array() || a->size() != 3 || !(*a)[0].is_number() || !(*a)[1].is_number() || !(*a)[2].is_number())
				{
					problems.push_back(where + "." + key + " must be 3 numbers (model cm)");
					return false;
				}
				v = { (*a)[0].get<float>(), (*a)[1].get<float>(), (*a)[2].get<float>() };
				return true;
			};
			const bool minOk = vec("boxMinCm", part.lo), maxOk = vec("boxMaxCm", part.hi); // both read: both reported
			if (minOk && maxOk && (part.lo.x > part.hi.x || part.lo.y > part.hi.y || part.lo.z > part.hi.z))
				problems.push_back(where + ": boxMinCm must be <= boxMaxCm on every axis");
			parts.push_back(part);
		}
	}
	if (!problems.empty())
	{
		// refused whole: a half-read list would hide some parts and not others, with no way to tell from the game
		std::wstring msg = L"ARENA PARTS REFUSED " + Debug::ToWideString(m_partsPath.c_str()) + L" (" + std::to_wstring(problems.size()) +
			L" problems, no part is hidden):\n";
		for (const std::string& p : problems) msg += L"  - " + Debug::ToWideString(p.c_str()) + L"\n";
		Debug::Log(msg);
		return;
	}
	for (const Part& part : parts)
	{
		// 0 on a scene restart is expected (the model is cached, already trimmed); 0 on the first start = a stale box
		const int dropped = m_mesh->RemoveTrianglesInside(part.lo, part.hi);
		Debug::Log(L"Arena: hidden part \"" + Debug::ToWideString(part.name.c_str()) + L"\": " + std::to_wstring(dropped) + L" triangles\n");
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