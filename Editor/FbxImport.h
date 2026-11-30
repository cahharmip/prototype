#pragma once
#include <string>

// FBX -> .anim through Tools/AssetConverter (built next to the editor as AssetConverter.exe): the editor itself
// never reads an FBX: assimp stays out of the game and the editor.
namespace FbxImport
{
	// the Windows open-file box filtered to .fbx; false = cancelled. `path` is the picked file (UTF-8)
	bool PickFbx(std::string& path);
	// runs AssetConverter --anim <fbx> <anim> [--in-place] and waits for it; false = it failed, `message` says why
	// (its stderr). inPlace: the hips keep their height but not their travel (no root motion)
	bool ConvertAnimation(const std::string& fbx, const std::string& anim, bool inPlace, std::string& message);
	// "Game/Assets/Animations/Imported/<actorId>/<file name>.anim": where an imported clip of that actor goes
	std::string AnimPathFor(const std::string& actorId, const std::string& fbx);
	// the file name without folder or extension, letters / digits / _ only (a clip id the actor file accepts)
	std::string ClipIdFor(const std::string& fbx);
}
