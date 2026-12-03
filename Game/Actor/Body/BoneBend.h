#pragma once
#include "BendRoles.h"
#include "IActorBodyReaction.h"
#include <string>
#include <vector>

// The procedural hit reaction: after the animation blend, the listed bones turn away from the blow, by how hard and
// from which side it came. One hurt clip gives many reactions (4 directions x 3 kinds). The data is the actor file's
// "reactions.boneBend": per kind its timing, and per bone its role, share and degrees by direction.
//   flinch     a hit that doesn't stagger: its own clock (seconds of the body's time), held by a hit stop
//   hurt       the stagger: on the hurt clip's track, rises over riseFrames, settled by frames
//   countered  on the countered clip's track, settled by frames
class BoneBend : public IActorBodyReaction
{
public:
	void Read(DataReader& section) override;
	void Start(const BodyBlow& blow, HitReaction::Kind kind) override;
	void Apply(const BodyReactionFrame& frame) override;
	void ApplyClip(Skeleton& skeleton, HitReaction::Kind kind, float progress) override;
	int ClipFrames(HitReaction::Kind kind) const override;
	void DrawTuningUI() override;

private:
	struct BendBone
	{
		std::string bone;
		std::string roleId;
		BendRole role = nullptr;
		float share = 1.0f;
		HitReaction::DegreeTable degrees;
	};
	void Pose(Skeleton& skeleton, HitReaction::Kind kind, float progress) const;
	void ClearBones(Skeleton& skeleton) const;

	float m_flinchSeconds = 0.25f;
	int m_hurtFrames = 18;
	int m_hurtRiseFrames = 3;
	int m_counteredFrames = 120;
	std::vector<BendBone> m_bones; // file order = the order they are posed in
	// a reaction that starts keeps that blow's lean until it is over, so a later hit never swings a bend mid-way
	HitReaction::Lean m_lean[(int)HitReaction::Kind::Count];
	float m_flinchTime = -1.0f; // < 0 = no flinch running
};
