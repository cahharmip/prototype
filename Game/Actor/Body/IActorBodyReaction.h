#pragma once
#include "../../Data/ISectionReader.h"
#include "../../GameObject/HitReaction.h"

class Skeleton;

struct BodyBlow
{
	DirectX::XMFLOAT3 push{};
	float victimYawDegrees = 0.0f;
};

struct BodyReactionFrame
{
	Skeleton* skeleton = nullptr;
	float deltaTime = 0.0f;
	bool isHeld = false;
	bool isReactionClipPlaying = false;
};

class IActorBodyReaction : public ISectionReader
{
public:
	virtual void Start(const BodyBlow& blow, HitReaction::Type kind) = 0;
	virtual void Apply(const BodyReactionFrame& frame) = 0;
	virtual void ApplyClip(Skeleton& skeleton, HitReaction::Type kind, float progress) { (void)skeleton; (void)kind; (void)progress; }
	virtual int ClipFrames(HitReaction::Type kind) const { (void)kind; return 0; }
	virtual void DrawTuningUI() {}
};
