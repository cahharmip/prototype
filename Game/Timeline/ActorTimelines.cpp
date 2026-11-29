#include "ActorTimelines.h"
#include "../Actor/Runtime/Motion.h"
#include "../../Engine/Component/AnimationData.h"
#include "../../Engine/Core/AssetCache.h"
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

TimelineFile::Offer ActorTimelines::OfferOf(const ActorBody::BodyDef& body)
{
	TimelineFile::Offer offer;
	offer.hitboxes = HitboxNames(body);
	offer.tracking = MotionRegistry::Ids();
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
