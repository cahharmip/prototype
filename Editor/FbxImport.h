#pragma once
#include <string>

namespace FbxImport
{
	bool PickFbx(std::string& path);
	bool ConvertAnimation(const std::string& fbx, const std::string& anim, bool inPlace, std::string& message);
	std::string AnimPathFor(const std::string& actorId, const std::string& fbx);
	std::string ClipIdFor(const std::string& fbx);
}
