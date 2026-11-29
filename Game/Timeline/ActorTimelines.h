#pragma once
#include "TimelineFile.h"
#include "../Actor/Body/ActorBody.h"
#include <string>
#include <vector>

// An actor's timelines belong to it: Game/Assets/Timelines/<actor id>/<name>.timeline. What a file of it may name
// comes from the actor and the registries, never from a list in code: its clips and attack colliders from the
// actor file's body section, its tracking motions from the MotionRegistry. The game and the editor's Timeline tab
// both build the offer here, so they hold a file to the same names.
namespace ActorTimelines
{
	constexpr const char* kRoot = "Game/Assets/Timelines/";
	constexpr const char* kExtension = ".timeline";

	std::string FolderOf(const std::string& actorId);
	std::string PathOf(const std::string& actorId, const std::string& name);
	// every <name>.timeline in the actor's folder, sorted by name, so the game and the editor list them in one stable
	// order whatever the file system returns (empty: no folder)
	std::vector<std::string> NamesOf(const std::string& actorId);

	// the colliders a hitbox track may turn on: the body's attack colliders, in the actor file's order
	std::vector<std::string> HitboxNames(const ActorBody::BodyDef& body);
	// the whole offer from the files alone: each clip's length read from its .anim header (the same frame rule the
	// game bakes with), so the editor checks a file exactly as the game will without loading the actor
	TimelineFile::Offer OfferOf(const ActorBody::BodyDef& body);
}
