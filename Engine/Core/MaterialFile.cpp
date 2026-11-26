#include "MaterialFile.h"
#include "Material.h"
#include "Texture.h"
#include "../Component/MeshRenderer.h"
#include "JsonUtil.h"
#include <fstream>

using nlohmann::json;

bool ReadMaterialFile(const std::string& path, MaterialFile& out)
{
	out = MaterialFile{};
	out.path = path;
	const std::wstring wpath(path.begin(), path.end());
	std::ifstream in(path);
	json j = in ? json::parse(in, nullptr, false) : json();
	const bool ok = in && !j.is_discarded() && j.is_object();
	if (!ok)
	{
		Debug::Log(L"Material file " + wpath + (in ? L" is broken" : L" is missing") + L": one default slot is used\n");
		out.slotJson.push_back("{}");
		return false;
	}
	JsonUtil::Get(j, "normalMap", out.normalMap);
	JsonUtil::Get(j, "specularMap", out.specularMap);
	JsonUtil::Get(j, "materialIdMap", out.materialIdMap);
	if (auto s = j.find("slots"); s != j.end() && s->is_array())
		for (const json& slot : *s) out.slotJson.push_back(slot.is_object() ? slot.dump() : "{}");
	if (out.slotJson.empty()) out.slotJson.push_back("{}"); // at least the base material
	return true;
}

bool ApplyMaterialSet(ID3D11Device* device, MeshRenderer& mesh, MaterialSet& set, LPCWSTR vertexShader)
{
	if (!set.built) // first user of the file: build the shared materials + maps once
	{
		set.built = true;
		set.buildOk = true;
		set.vertexShader = vertexShader;
		for (const std::string& text : set.file.slotJson)
		{
			json j = json::parse(text, nullptr, false);
			if (j.is_discarded()) j = json::object();
			std::string model = "default";
			JsonUtil::Get(j, "model", model);
			auto m = std::make_shared<Material>();
			set.buildOk &= m->Create(device, vertexShader, Material::ModelFromName(model));
			m->FromJson(j);
			set.slots.push_back(std::move(m));
		}
		if (!set.file.normalMap.empty())
		{
			set.normalMap = std::make_shared<Texture>();
			if (!set.normalMap->Load(device, set.file.normalMap, false)) set.normalMap.reset(); // data: no sRGB decode
		}
		if (!set.file.specularMap.empty())
		{
			set.specularMap = std::make_shared<Texture>();
			if (!set.specularMap->Load(device, set.file.specularMap, true)) set.specularMap.reset();
		}
		for (const std::shared_ptr<Material>& m : set.slots)
		{
			m->hasNormalMap = set.normalMap != nullptr;
			m->hasSpecularMap = set.specularMap != nullptr;
		}
	}
	else if (set.vertexShader != vertexShader)
	{
		// the shared slots carry ONE vertex shader (skinned or static): a mesh of the other kind can't share them
		Debug::Log(L"Material file " + std::wstring(set.file.path.begin(), set.file.path.end()) + L" is shared by meshes with "
			L"different vertex shaders: the first one (" + set.vertexShader + L") is used\n");
	}
	mesh.SetSlotMaterials(set.slots);
	mesh.SetSurfaceMaps(set.normalMap, set.specularMap);
	return set.buildOk;
}

bool SaveMaterialSet(MaterialSet& set)
{
	json j;
	j["normalMap"] = set.file.normalMap;
	j["specularMap"] = set.file.specularMap;
	j["materialIdMap"] = set.file.materialIdMap;
	json slots = json::array();
	set.file.slotJson.clear();
	for (const std::shared_ptr<Material>& m : set.slots)
	{
		json s;
		m->ToJson(s);
		set.file.slotJson.push_back(s.dump());
		slots.push_back(std::move(s));
	}
	j["slots"] = std::move(slots);
	JsonUtil::RoundAll(j);
	std::ofstream out(set.file.path);
	if (!out) return false;
	out << j.dump(2);
	set.loaded = (bool)out;
	return set.loaded;
}
