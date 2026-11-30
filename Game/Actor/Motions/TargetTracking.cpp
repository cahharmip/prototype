#include "../Runtime/Motion.h"
#include "../../../Engine/Core/GameObject.h"
#include "../../GameObject/StageMover.h"
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <memory>

// The motions that bring a body to a distance from its target during a wind-up, so a target that stands still is hit
// wherever it stood when the attack started. Each runs every frame of its window with t = 0..1.
namespace
{
	// Slide so that at the END of the window the target is exactly `reach` away: the rest of the gap is split over
	// the frames left (t goes 0 .. (n-1)/n, so the last frame closes it all). The target then stands where the coming
	// hit ends. First frame of a window (t went back): no previous t, so wait a frame.
	void LandAtReach(MotionOwner& owner, float reach, float maxStep, float progress, float lastProgress)
	{
		const GameObject* target = owner.MotionTarget();
		if (target == nullptr || lastProgress < 0.0f || progress <= lastProgress) return;

		GameObject& body = owner.MovedBody();
		DirectX::XMFLOAT3 pos = body.transform->GetPosition();
		DirectX::XMFLOAT3 targetPos = target->transform->GetPosition();
		float dx = targetPos.x - pos.x;
		float dz = targetPos.z - pos.z;
		float distance = sqrtf(dx * dx + dz * dz);
		if (distance < FLT_EPSILON) return;

		float framesLeftShare = (std::min)(1.0f, (progress - lastProgress) / (std::max)(1e-4f, 1.0f - progress));
		float step = std::clamp((distance - reach) * framesLeftShare, -maxStep, maxStep); // + = step in
		pos.x += dx / distance * step;
		pos.z += dz / distance * step;
		StageMover::Move(&body, pos);
	}

	// Motion warping, light version: while the wind-up tracks the target, also slide toward / away from it, a share
	// of the distance error per frame, so that at release the distance matches the clip's baked lunge.
	void WarpToReach(MotionOwner& owner, const MotionNumbers& numbers)
	{
		const GameObject* target = owner.MotionTarget();
		if (target == nullptr) return;

		GameObject& body = owner.MovedBody();
		DirectX::XMFLOAT3 pos = body.transform->GetPosition();
		DirectX::XMFLOAT3 targetPos = target->transform->GetPosition();
		float dx = targetPos.x - pos.x;
		float dz = targetPos.z - pos.z;
		float distance = sqrtf(dx * dx + dz * dz);
		if (distance < FLT_EPSILON) return;

		float error = distance - numbers.reach;     // + = too far (step in), - = too close (step back)
		float step = std::clamp(error * numbers.warpGain, -numbers.maxStep, numbers.maxStep);

		pos.x += dx / distance * step;
		pos.z += dz / distance * step;
		StageMover::Move(&body, pos);
	}

	// what a wind-up remembers on one body: its last t (a hit stop plays the same t again, so it must not turn twice)
	struct LastProgress : MotionState
	{
		float t = -1.0f;
	};
	std::unique_ptr<MotionState> NewLastProgress() { return std::make_unique<LastProgress>(); }

	// The body twists into the strike direction little by little (0 at the start of the wind-up, full at the lock)
	// while the neck turns the same amount back, so the FACE stays on the target the whole wind-up.
	void TwistWindUp(MotionOwner& owner, MotionState& state, float progress, const MotionNumbers& numbers, bool landExactly)
	{
		MotionTurner& turner = *owner.Turner(); // a turning motion: offered only to a body with a turner
		turner.KeepHeadTwist();
		LastProgress& last = static_cast<LastProgress&>(state);
		if (progress == last.t) return; // a hit stop plays the same t again: don't turn twice
		float lastProgress = last.t;
		last.t = progress;

		float w = progress * progress * (3.0f - 2.0f * progress); // smoothstep
		float bodyOffset = turner.WindUpYawOffset() * w;
		turner.AimAtTarget(bodyOffset);
		if (landExactly) LandAtReach(owner, numbers.reach, numbers.maxStep, progress, lastProgress);
		else WarpToReach(owner, numbers);

		turner.TwistHead(-bodyOffset);
	}

	// Outside its window the twisting wind-up forgets its last t, so its next window starts fresh
	void ForgetTwist(MotionOwner&, MotionState& state) { static_cast<LastProgress&>(state).t = -1.0f; }

	// Face the target and slide to the window's reach. No yaw offset or head twist.
	void FaceAndLand(MotionOwner& owner, MotionState& state, float progress, const MotionNumbers& numbers)
	{
		// a hit stop calls it again with the same t: don't turn twice. A new window never starts at the last
		// window's t, so the guard needs no reset.
		LastProgress& last = static_cast<LastProgress&>(state);
		if (progress == last.t) return;
		float lastProgress = last.t;
		last.t = progress;

		owner.Turner()->AimAtTarget(0.0f); // a turning motion: offered only to a body with a turner
		LandAtReach(owner, numbers.reach, numbers.maxStep, progress, lastProgress);
	}

	// nothing on purpose: the engine's interpolation track calls a reset EVERY frame outside the window (see FaceAndLand)
	void KeepFace(MotionOwner&, MotionState&) {}

	// The memory keys: the two twisting wind-ups share one last t on a body, and so do all the face-and-land names,
	// because one body has one turn (a window of one name follows a window of another in the same attack)
	constexpr const char* kTwistMemory = "twistWindUp";
	constexpr const char* kFaceMemory = "faceAndLand";
}

MotionDef MakeTwistWarpMotion()
{
	MotionDef d;
	d.description = "Twists into the strike while the face stays on the target, and warps toward the reach (a share of the gap per frame).";
	d.reads = { MotionNumber::Reach, MotionNumber::WarpGain, MotionNumber::MaxStep };
	d.memory = kTwistMemory;
	d.newState = &NewLastProgress;
	d.apply = [](MotionOwner& o, MotionState& s, float t, const MotionNumbers& n) { TwistWindUp(o, s, t, n, false); };
	d.reset = &ForgetTwist;
	d.turns = true;
	return d;
}

MotionDef MakeTwistLandMotion()
{
	MotionDef d;
	d.description = "Twists into the strike while the face stays on the target, and lands exactly on the reach by the window's end.";
	d.reads = { MotionNumber::Reach, MotionNumber::MaxStep };
	d.memory = kTwistMemory;
	d.newState = &NewLastProgress;
	d.apply = [](MotionOwner& o, MotionState& s, float t, const MotionNumbers& n) { TwistWindUp(o, s, t, n, true); };
	d.reset = &ForgetTwist;
	d.turns = true;
	return d;
}

MotionDef MakeFaceLandMotion()
{
	MotionDef d;
	d.description = "Faces the target and lands exactly on the reach by the window's end.";
	d.reads = { MotionNumber::Reach, MotionNumber::MaxStep };
	d.memory = kFaceMemory;
	d.newState = &NewLastProgress;
	d.apply = &FaceAndLand;
	d.reset = &KeepFace;
	d.turns = true;
	return d;
}
