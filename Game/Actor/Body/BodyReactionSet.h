#pragma once
#include "IActorBodyReaction.h"
#include <memory>
#include <string>
#include <vector>

struct BodyReactionSet
{
	float sideSwingDegrees = 0.0f;
	std::vector<std::unique_ptr<IActorBodyReaction>> reactions;

	bool Load(const std::string& actorFile);
	void Start(const BodyBlow& blow, HitReaction::Type kind);
	void Apply(const BodyReactionFrame& frame);
	void ApplyClip(Skeleton& skeleton, HitReaction::Type kind, float progress);
	int ClipFrames(HitReaction::Type kind) const;
	void DrawTuningUI();

	static std::unique_ptr<IActorBodyReaction> CreateReaction(const std::string& id);
};
