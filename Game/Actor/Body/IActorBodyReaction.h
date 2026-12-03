#pragma once
#include "../../Data/ISectionReader.h"
#include "../../GameObject/HitReaction.h"

class Skeleton;

// the blow a reaction starts from: which way it carries the body, and which way the body faced when it landed
struct BodyBlow
{
	DirectX::XMFLOAT3 push{};
	float victimYawDegrees = 0.0f;
};

// what a reaction gets every frame, after the animation blend and before skinning
struct BodyReactionFrame
{
	Skeleton* skeleton = nullptr;
	float deltaTime = 0.0f;              // the body's own game time this frame
	bool isHeld = false;                 // a hit stop holds the body's clip: a reaction holds with it
	bool isReactionClipPlaying = false;  // a reaction clip (hurt, countered, death) owns the reaction bones now
};

// A reaction that needs the body to run (the bone bend, later a physical hit reaction). The body holds a list of them,
// one per entry of its actor file's "reactions" section; a new one is a new class plus one line in BodyReactionSet.cpp.
// It reads its own entry (ISectionReader).
class IActorBodyReaction : public ISectionReader
{
public:
	// a blow landed and the verdict says how the body takes it
	virtual void Start(const BodyBlow& blow, HitReaction::Kind kind) = 0;
	// every frame: a reaction that runs on its own clock
	virtual void Apply(const BodyReactionFrame& frame) = 0;
	// a reaction clip's own track, at its frame (progress 0..1 of the part of the clip the reaction uses)
	virtual void ApplyClip(Skeleton& skeleton, HitReaction::Kind kind, float progress) { (void)skeleton; (void)kind; (void)progress; }
	// how many frames of that kind's reaction clip it runs on (0 = it doesn't use the clip)
	virtual int ClipFrames(HitReaction::Kind kind) const { (void)kind; return 0; }
	virtual void DrawTuningUI() {}
};
