#pragma once
#include "BendRoles.h"
#include "IActorBodyReaction.h"
#include <string>
#include <vector>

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
	std::vector<BendBone> m_bones;
	HitReaction::Lean m_lean[(int)HitReaction::Kind::Count];
	float m_flinchTime = -1.0f;
};
