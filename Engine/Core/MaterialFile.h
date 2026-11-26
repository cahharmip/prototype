#pragma once
#include "../pch.h"
#include <vector>
#include <memory>

class MeshRenderer;
class Material;
class Texture;

// R09 material file (マテリアルファイル, like a Unity material asset / Unreal material instances for one mesh):
// Game/Assets/Materials/<character>.mat.json holds the mesh's surface maps, its material ID map and one entry
// per material slot (name, shading model, every parameter).
struct MaterialFile
{
	std::string path;
	std::string normalMap, specularMap, materialIdMap; // empty = none
	std::vector<std::string> slotJson;                  // one JSON object per slot (kept as text: the 25k-line JSON
	                                                    // header stays out of every file that includes this one)
	int SlotCount() const { return (int)slotJson.size(); }
};

// R09b asset vs instance (アセットとインスタンス, Unity sharedMaterial / Unreal material instance assets): ONE set of
// Material objects per file, owned by the ResourceManager and shared by every mesh that uses the file (the fight,
// look-dev and title fighters). Tuning edits land on the shared objects, so they survive a scene switch (F2).
struct MaterialSet
{
	MaterialFile file;
	std::vector<std::shared_ptr<Material>> slots; // built on first Apply (they need the device + a vertex shader)
	std::shared_ptr<Texture> normalMap, specularMap; // R09c: shared too, so the slots' has*Map flags match them
	std::wstring vertexShader;                    // the one the slots were built with (a different one is logged)
	bool built = false, buildOk = false;
	bool loaded = false;                          // false = the file was missing / broken: one default slot
};

// a missing or broken file still gives ONE default slot (the code defaults) so the mesh never turns invisible
// (fallback asset); returns false and logs in that case
bool ReadMaterialFile(const std::string& path, MaterialFile& out);
// LoadAssets: split by set.file.materialIdMap first (before Init); SetupMaterial: this (after Init)
bool ApplyMaterialSet(ID3D11Device* device, MeshRenderer& mesh, MaterialSet& set, LPCWSTR vertexShader);
bool SaveMaterialSet(MaterialSet& set); // writes the shared materials' current values back to the file
