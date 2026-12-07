#pragma once
#include "../pch.h"
#include "../Component/MeshData.h"
#include "../Component/AnimationData.h"

namespace AssetCache
{
	bool ReadAnimationFile(const std::string& animPath, AnimationData& outAnim, const MeshData* bindMesh);
	bool ReadAnimationSeconds(const std::string& animPath, double& outSeconds);
	bool ReadModelFile(const std::string& modelPath, MeshData& outMesh, std::vector<std::vector<unsigned char>>& outTextureBytes);
}
