#include "../Runtime/Motion.h"
#include "../../../Engine/Core/GameObject.h"
#include "../../GameObject/StageMover.h"
#include <algorithm>
#include <cfloat>
#include <cmath>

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

	// The body twists into the strike direction little by little (0 at the start of the wind-up, full at the lock)
	// while the neck turns the same amount back, so the FACE stays on the target the whole wind-up.
	void TwistWindUp(MotionOwner& owner, float progress, const MotionNumbers& numbers, bool landExactly)
	{
		owner.KeepHeadTwist();
		MotionMemory& memory = owner.Memory();
		if (progress == memory.lastTwistProgress) return; // a hit stop plays the same t again: don't turn twice
		float lastProgress = memory.lastTwistProgress;
		memory.lastTwistProgress = progress;

		float w = progress * progress * (3.0f - 2.0f * progress); // smoothstep
		float bodyOffset = owner.WindUpYawOffset() * w;
		owner.AimAtTarget(bodyOffset);
		if (landExactly) LandAtReach(owner, numbers.reach, numbers.maxStep, progress, lastProgress);
		else WarpToReach(owner, numbers);

		owner.TwistHead(-bodyOffset);
	}

	// Outside its window the twisting wind-up forgets its last t, so its next window starts fresh
	void ForgetTwist(MotionOwner& owner) { owner.Memory().lastTwistProgress = -1.0f; }

	// Face the target and slide to the window's reach. No yaw offset or head twist.
	void FaceAndLand(MotionOwner& owner, float progress, const MotionNumbers& numbers)
	{
		// a hit stop calls it again with the same t: don't turn twice. A new window never starts at the last
		// window's t, so the guard needs no reset.
		MotionMemory& memory = owner.Memory();
		if (progress == memory.lastFaceProgress) return;
		float lastProgress = memory.lastFaceProgress;
		memory.lastFaceProgress = progress;

		owner.AimAtTarget(0.0f);
		LandAtReach(owner, numbers.reach, numbers.maxStep, progress, lastProgress);
	}

	// nothing on purpose: the engine's interpolation track calls a reset EVERY frame outside the window (see FaceAndLand)
	void KeepFace(MotionOwner&) {}
}

MotionDef MakeTwistWarpMotion()
{
	return { "", "Twists into the strike while the face stays on the target, and warps toward the reach (a share of the gap per frame).",
		{ MotionNumber::Reach, MotionNumber::WarpGain, MotionNumber::MaxStep },
		[](MotionOwner& o, float t, const MotionNumbers& n) { TwistWindUp(o, t, n, false); }, &ForgetTwist };
}

MotionDef MakeTwistLandMotion()
{
	return { "", "Twists into the strike while the face stays on the target, and lands exactly on the reach by the window's end.",
		{ MotionNumber::Reach, MotionNumber::MaxStep },
		[](MotionOwner& o, float t, const MotionNumbers& n) { TwistWindUp(o, t, n, true); }, &ForgetTwist };
}

MotionDef MakeFaceLandMotion()
{
	return { "", "Faces the target and lands exactly on the reach by the window's end.",
		{ MotionNumber::Reach, MotionNumber::MaxStep }, &FaceAndLand, &KeepFace };
}
