#pragma once
#include "IActorBodyReaction.h"
#include <memory>
#include <string>
#include <vector>

// The actor file's "reactions" section:
//   "push": { "sideSwingDegrees" }   how far a side blow turns the push off the attacker -> victim line (the body's
//                                    knockback and every reaction read that push)
//   every other key names a reaction (registered below by name) and holds its own numbers, read by the reaction
// A missing section = no reactions and a straight push. A key no reaction is registered for is a warning.
struct BodyReactionSet
{
	float sideSwingDegrees = 0.0f;
	std::vector<std::unique_ptr<IActorBodyReaction>> reactions; // file order

	bool Load(const std::string& actorFile); // false = the file could not be read (logged)
	void Start(const BodyBlow& blow, HitReaction::Kind kind);
	void Apply(const BodyReactionFrame& frame);
	void ApplyClip(Skeleton& skeleton, HitReaction::Kind kind, float progress);
	int ClipFrames(HitReaction::Kind kind) const; // the longest any reaction uses (at least 1)
	void DrawTuningUI();

	// null = no reaction registered by that name (the list is in BodyReactionSet.cpp)
	static std::unique_ptr<IActorBodyReaction> CreateReaction(const std::string& id);
};
