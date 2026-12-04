#pragma once
#include "TimelineFile.h"
#include "../Actor/Body/ActorBody.h"
#include "../../Engine/Library/nlohmann/json_fwd.hpp"
#include <string>
#include <vector>

// An actor's timelines belong to it: Game/Assets/Timelines/<actor id>/<name>.timeline. What a file of it may name
// comes from the actor and the registries, never from a list in code: its clips and attack colliders from the
// actor file's body section, its tracking motions from the MotionRegistry, its params from the states whose Task
// plays it. The game and the editor's Timeline tab both build the offer here, so they hold a file to the same names.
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
	// the turning motions need a body with its own turn (MotionOwner::Turner). The one such body is the enemy's C++
	// class until its states are actor states, so it is told apart here by the actor id that class is built for
	bool BodyTurnsForMotions(const std::string& actorId);
	// the whole offer from the files alone: each clip's length read from its .anim header (the same frame rule the
	// game bakes with), the motions that actor's body can run, so the editor checks a file exactly as the game will
	// without loading the actor. No params: they depend on the file (ParamsFor)
	TimelineFile::Offer OfferOf(const ActorBody::BodyDef& body, const std::string& actorId);
	// The on / off params a file may write: those of the states whose tuning names it ("timeline": "<name>", at any
	// depth of the tuning; a state's params include its parent groups'). A file played by several states may write
	// only the params every one of them has, since each state's Task builds its own copy against its own params.
	// Empty = no state plays it (no param track is offered).
	std::vector<std::string> ParamsFor(const nlohmann::json& actorFile, const std::string& timeline);
	// every body reaction kind a bodyReaction track may name (HitReaction's kinds, by their file words)
	std::vector<std::string> ReactionNames();
	// the reactions an actor's timelines may play: every kind when its actor file has a "reactions" section (its
	// BodyReactionSet reads it), none otherwise
	std::vector<std::string> ReactionsOf(const nlohmann::json& actorFile);
	// a tuning file that covers one actor's timelines names it ("actor": "<id>"); "" = it names none (it covers all)
	std::string ActorOfTuning(const nlohmann::json& tuningFile);
}
