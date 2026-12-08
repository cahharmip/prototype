#pragma once
#include "TimelineFile.h"
#include "../Actor/Body/ActorBody.h"
#include "../../Engine/Library/nlohmann/json_fwd.hpp"
#include <string>
#include <vector>

namespace ActorTimelines
{
	constexpr const char* kRoot = "Game/Assets/Timelines/";
	constexpr const char* kExtension = ".timeline";

	std::string FolderOf(const std::string& actorId);
	std::string PathOf(const std::string& actorId, const std::string& name);
	std::vector<std::string> NamesOf(const std::string& actorId);

	std::vector<std::string> HitboxNames(const ActorBody::BodyDef& body);
	bool BodyTurnsForMotions(const std::string& actorId);
	TimelineFile::Offer OfferOf(const ActorBody::BodyDef& body, const std::string& actorId);
	std::vector<std::string> ParamsFor(const nlohmann::json& actorFile, const std::string& timeline);
	std::vector<std::string> GetReactionNames();
	std::vector<std::string> ReactionsOf(const nlohmann::json& actorFile);
	std::string ActorOfTuning(const nlohmann::json& tuningFile);
}
