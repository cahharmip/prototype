#include "ActorTimelines.h"
#include "../Actor/Runtime/Motion.h"
#include "../../Engine/Component/AnimationData.h"
#include "../../Engine/Core/AssetCache.h"
#include "../../Engine/Library/nlohmann/json.hpp"
#include "../GameObject/HitReaction.h"
#include "../Scene/FightCast.h"
#include <algorithm>
#include <filesystem>

std::string ActorTimelines::FolderOf(const std::string& actorId) { return std::string(kRoot) + actorId + "/"; }

std::string ActorTimelines::PathOf(const std::string& actorId, const std::string& name) { return FolderOf(actorId) + name + kExtension; }

std::vector<std::string> ActorTimelines::NamesOf(const std::string& actorId)
{
	std::vector<std::string> names;
	std::error_code ec;
	for (const auto& file : std::filesystem::directory_iterator(FolderOf(actorId), ec))
		if (file.is_regular_file(ec) && file.path().extension() == kExtension) names.push_back(file.path().stem().string());
	std::sort(names.begin(), names.end());
	return names;
}

std::vector<std::string> ActorTimelines::HitboxNames(const ActorBody::BodyDef& body)
{
	std::vector<std::string> names;
	for (const ActorBody::ColliderDef& c : body.colliders)
		if (c.role == ActorBody::ColliderRole::Attack) names.push_back(c.id);
	return names;
}

bool ActorTimelines::BodyTurnsForMotions(const std::string& actorId) { return actorId == FightCast::kEnemyActorId; }

TimelineFile::Offer ActorTimelines::OfferOf(const ActorBody::BodyDef& body, const std::string& actorId)
{
	TimelineFile::Offer offer;
	offer.hitboxes = HitboxNames(body);
	offer.tracking = MotionRegistry::IdsFor(BodyTurnsForMotions(actorId));
	offer.vfx = TimelineFile::VfxNames();
	offer.clipFrames = [clips = body.clips](const std::string& clip)
		{
			for (const ActorBody::ClipDef& c : clips)
			{
				double seconds = 0.0;
				if (clip == c.id) return AssetCache::ReadAnimationSeconds(c.file, seconds) ? AnimationData::FrameCount(seconds) : -1;
			}
			return -1;
		};
	return offer;
}

namespace
{
	bool NamesTimeline(const nlohmann::json& tuning, const std::string& timeline)
	{
		if (tuning.is_object())
			for (auto it = tuning.begin(); it != tuning.end(); ++it)
				if ((it.key() == "timeline" && it->is_string() && it->get<std::string>() == timeline) || NamesTimeline(*it, timeline)) return true;
		if (tuning.is_array())
			for (const nlohmann::json& v : tuning) if (NamesTimeline(v, timeline)) return true;
		return false;
	}

	// a state's bool params, its parent groups' too (the game's instance schema holds both)
	std::vector<std::string> BoolParamsOf(const nlohmann::json& states, const nlohmann::json& state)
	{
		std::vector<std::string> ids;
		const nlohmann::json* s = &state;
		for (int depth = 0; s != nullptr && depth < 64; ++depth) // a parent loop is the loader's to refuse
		{
			if (auto params = s->find("params"); params != s->end() && params->is_array())
				for (const nlohmann::json& p : *params)
					if (p.is_object() && p.value("type", "") == "bool" && p.contains("id") && p["id"].is_string()) ids.push_back(p["id"].get<std::string>());
			const std::string parent = s->value("parent", "");
			s = nullptr;
			for (const nlohmann::json& other : states)
				if (!parent.empty() && other.is_object() && other.value("id", "") == parent) s = &other;
		}
		return ids;
	}
}

std::vector<std::string> ActorTimelines::ParamsFor(const nlohmann::json& actorFile, const std::string& timeline)
{
	bool any = false;
	std::vector<std::string> common;
	const nlohmann::json* behavior = actorFile.is_object() && actorFile.contains("behavior") ? &actorFile["behavior"] : nullptr;
	const nlohmann::json* layers = behavior != nullptr && behavior->is_object() && behavior->contains("layers") ? &(*behavior)["layers"] : nullptr;
	if (layers == nullptr || !layers->is_array()) return common;
	for (const nlohmann::json& layer : *layers)
	{
		if (!layer.is_object() || !layer.contains("states") || !layer["states"].is_array()) continue;
		const nlohmann::json& states = layer["states"];
		for (const nlohmann::json& state : states)
		{
			if (!state.is_object() || !state.contains("tuning") || !NamesTimeline(state["tuning"], timeline)) continue;
			const std::vector<std::string> own = BoolParamsOf(states, state);
			if (!any) common = own;
			else std::erase_if(common, [&](const std::string& id) { return std::find(own.begin(), own.end(), id) == own.end(); });
			any = true;
		}
	}
	return common;
}

std::vector<std::string> ActorTimelines::ReactionNames()
{
	std::vector<std::string> names;
	for (int kind = 0; kind < (int)HitReaction::Kind::Count; ++kind) names.push_back(HitReaction::KindName((HitReaction::Kind)kind));
	return names;
}

std::vector<std::string> ActorTimelines::ReactionsOf(const nlohmann::json& actorFile)
{
	return actorFile.is_object() && actorFile.contains("reactions") ? ReactionNames() : std::vector<std::string>{};
}

std::string ActorTimelines::ActorOfTuning(const nlohmann::json& tuningFile)
{
	return tuningFile.is_object() && tuningFile.contains("actor") && tuningFile["actor"].is_string() ? tuningFile["actor"].get<std::string>() : std::string();
}
