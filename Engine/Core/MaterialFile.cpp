#include "MaterialFile.h"
#include "Material.h"
#include "../Component/MeshRenderer.h"
#include "JsonUtil.h"
#include <fstream>

using nlohmann::json;

bool ReadMaterialFile(const std::string& path, MaterialFile& out)
{
	out = MaterialFile{};
	out.path = path;
	std::ifstream in(path);
	if (!in) { MessageBoxA(nullptr, path.c_str(), "Material file missing", MB_OK); return false; }
	json j = json::parse(in, nullptr, false);
	if (j.is_discarded() || !j.is_object()) { MessageBoxA(nullptr, path.c_str(), "Material file broken", MB_OK); return false; }
	out.normalMap = j.value("normalMap", "");
	out.specularMap = j.value("specularMap", "");
	out.materialIdMap = j.value("materialIdMap", "");
	if (auto s = j.find("slots"); s != j.end() && s->is_array())
		for (const json& slot : *s) out.slotJson.push_back(slot.dump());
	if (out.slotJson.empty()) out.slotJson.push_back("{}"); // at least the base material
	return true;
}

bool ApplyMaterialFile(ID3D11Device* device, MeshRenderer& mesh, const MaterialFile& file, LPCWSTR vertexShader)
{
	bool ok = true;
	for (int i = 0; i < file.SlotCount(); ++i)
	{
		json j = json::parse(file.slotJson[i], nullptr, false);
		if (j.is_discarded()) j = json::object();
		Material& m = mesh.GetSlotMaterial(i);
		ok &= m.Create(device, vertexShader, Material::ModelFromName(j.value("model", "default")));
		m.FromJson(j);
	}
	// after the slots exist: the maps' on/off flags are copied into every slot's material
	if (!file.normalMap.empty() || !file.specularMap.empty()) mesh.LoadSurfaceMaps(device, file.normalMap, file.specularMap);
	return ok;
}

bool SaveMaterialFile(MaterialFile& file, MeshRenderer& mesh)
{
	json j;
	j["normalMap"] = file.normalMap;
	j["specularMap"] = file.specularMap;
	j["materialIdMap"] = file.materialIdMap;
	json slots = json::array();
	file.slotJson.clear();
	for (int i = 0; i < mesh.GetSlotCount(); ++i)
	{
		json s;
		mesh.GetSlotMaterial(i).ToJson(s);
		file.slotJson.push_back(s.dump());
		slots.push_back(std::move(s));
	}
	j["slots"] = std::move(slots);
	JsonUtil::RoundAll(j);
	std::ofstream out(file.path);
	if (!out) return false;
	out << j.dump(2);
	return (bool)out;
}
