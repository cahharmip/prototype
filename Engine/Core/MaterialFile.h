#pragma once
#include "../pch.h"
#include <vector>

class MeshRenderer;

// R09 material file (マテリアルファイル, like a Unity material asset / Unreal material instances for one mesh):
// Game/Assets/Materials/<character>.mat.json holds the mesh's surface maps, its material ID map and one entry
// per material slot (name, shading model, every parameter). The character's code only names the file:
//   LoadAssets:    ReadMaterialFile -> mesh.Load -> SplitIntoSlots(materialIdMap, slots)  (before Init)
//   SetupMaterial: ApplyMaterialFile (shaders from the cache, parameters, maps)           (after Init)
//   Materials panel: SaveMaterialFile writes the tuned values back.
struct MaterialFile
{
	std::string path;
	std::string normalMap, specularMap, materialIdMap; // empty = none
	std::vector<std::string> slotJson;                  // one JSON object per slot (kept as text: the 25k-line JSON
	                                                    // header stays out of every file that includes this one)
	int SlotCount() const { return (int)slotJson.size(); }
};

bool ReadMaterialFile(const std::string& path, MaterialFile& out);
bool ApplyMaterialFile(ID3D11Device* device, MeshRenderer& mesh, const MaterialFile& file, LPCWSTR vertexShader);
bool SaveMaterialFile(MaterialFile& file, MeshRenderer& mesh);
