#pragma once
#include "../../pch.h"
#include "../Component/MeshData.h"
#include "../Component/AnimationData.h"

// Clips made by the animation editor (Game/Assets/Model/Animations/Edited/*.anim).
// The .anim file IS the source, there is no FBX behind it: just the keys, read straight into AnimationData.
// ResourceManager::LoadAnimation() reads a path ending in ".anim" with this.
// Converted models (asset_pipeline_playground: convert_model.bat / convert_arena.bat): Game/Assets/Model/*.model.
// Static (the arena, node transforms baked in) and skinned (bones + node tree kept) use the same layout.
// ResourceManager::LoadModel() reads a path ending in ".model" with this; the GPU textures are made there.
// (The cooked FBX cache from the playground can go into this same namespace later.)
namespace AssetCache
{
	bool ReadAnimationFile(const std::string& animPath, AnimationData& outAnim, const MeshData* bindMesh);
	// textureBytes[material] = the image file as stored (png / jpg), empty = no texture
	bool ReadModelFile(const std::string& modelPath, MeshData& outMesh, std::vector<std::vector<unsigned char>>& outTextureBytes);
}
