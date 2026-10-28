#pragma once
#include "../../pch.h"
#include "../Component/MeshData.h"
#include "../Component/AnimationData.h"

// Clips made by the animation editor (Game/Assets/Model/Animations/Edited/*.anim).
// The .anim file IS the source, there is no FBX behind it: just the keys, read straight into AnimationData.
// ResourceManager::LoadAnimation() reads a path ending in ".anim" with this.
// (The cooked FBX cache from the playground can go into this same namespace later.)
namespace AssetCache
{
	bool ReadAnimationFile(const std::string& animPath, AnimationData& outAnim, const MeshData* bindMesh);
}
