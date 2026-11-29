#pragma once
#include <DirectXMath.h>
#include <string>
#include <vector>

// S17 (D-98) arena.json "hiddenParts": arena pieces removed at load, drawn AND collision. The cooked .model is one
// piece per material and keeps no part names, so a part is a box of its triangles in the model's own space (cm, the
// FBX's unit): the box stays on the part when the Arena scale is tuned.
struct ArenaHiddenPart
{
	std::string name;
	DirectX::XMFLOAT3 boxMinCm{}, boxMaxCm{};
};

// reads the whole list or nothing: returns every problem found (empty = `out` is the file's list). A half-read list
// would hide some parts and not others, with no way to tell from the game.
std::vector<std::string> LoadArenaHiddenParts(const std::string& path, std::vector<ArenaHiddenPart>& out);
