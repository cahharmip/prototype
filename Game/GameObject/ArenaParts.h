#pragma once
#include <DirectXMath.h>
#include <string>
#include <vector>

struct ArenaHiddenPart
{
	std::string name;
	DirectX::XMFLOAT3 boxMinCm{}, boxMaxCm{};
};

std::vector<std::string> LoadArenaHiddenParts(const std::string& path, std::vector<ArenaHiddenPart>& out);
