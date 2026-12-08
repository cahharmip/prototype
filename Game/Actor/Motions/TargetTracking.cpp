#include "../Runtime/Motion.h"
#include "../../../Engine/Core/GameObject.h"
#include "../../GameObject/ArenaMover.h"
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <memory>

namespace
{
	void LandAtReach(MotionOwner& owner, float reach, float maxStep, float progress, float lastProgress)
	{
		const GameObject* target = owner.GetMotionTarget();
		if (target == nullptr || lastProgress < 0.0f || progress <= lastProgress) return;

		GameObject& body = owner.GetMovedBody();
		DirectX::XMFLOAT3 pos = body.transform->GetPosition();
		DirectX::XMFLOAT3 targetPos = target->transform->GetPosition();
		float dx = targetPos.x - pos.x;
		float dz = targetPos.z - pos.z;
		float distance = sqrtf(dx * dx + dz * dz);
		if (distance < FLT_EPSILON) return;

		float framesLeftShare = (std::min)(1.0f, (progress - lastProgress) / (std::max)(1e-4f, 1.0f - progress));
		float step = std::clamp((distance - reach) * framesLeftShare, -maxStep, maxStep);
		pos.x += dx / distance * step;
		pos.z += dz / distance * step;
		ArenaMover::Move(&body, pos);
	}

	void WarpToReach(MotionOwner& owner, const MotionNumbers& numbers)
	{
		const GameObject* target = owner.GetMotionTarget();
		if (target == nullptr) return;

		GameObject& body = owner.GetMovedBody();
		DirectX::XMFLOAT3 pos = body.transform->GetPosition();
		DirectX::XMFLOAT3 targetPos = target->transform->GetPosition();
		float dx = targetPos.x - pos.x;
		float dz = targetPos.z - pos.z;
		float distance = sqrtf(dx * dx + dz * dz);
		if (distance < FLT_EPSILON) return;

		float error = distance - numbers.reach;
		float step = std::clamp(error * numbers.warpGain, -numbers.maxStep, numbers.maxStep);

		pos.x += dx / distance * step;
		pos.z += dz / distance * step;
		ArenaMover::Move(&body, pos);
	}

	struct LastProgress : MotionState
	{
		float t = -1.0f;
	};
	std::unique_ptr<MotionState> NewLastProgress() { return std::make_unique<LastProgress>(); }

	void TwistWindUp(MotionOwner& owner, MotionState& state, float progress, const MotionNumbers& numbers, bool landExactly)
	{
		MotionTurner& turner = *owner.GetTurner();
		turner.KeepHeadTwist();
		LastProgress& last = static_cast<LastProgress&>(state);
		if (progress == last.t) return;
		float lastProgress = last.t;
		last.t = progress;

		float w = progress * progress * (3.0f - 2.0f * progress);
		float bodyOffset = turner.GetWindUpYawOffset() * w;
		turner.AimAtTarget(bodyOffset);
		if (landExactly) LandAtReach(owner, numbers.reach, numbers.maxStep, progress, lastProgress);
		else WarpToReach(owner, numbers);

		turner.TwistHead(-bodyOffset);
	}

	void ForgetTwist(MotionOwner&, MotionState& state) { static_cast<LastProgress&>(state).t = -1.0f; }

	void FaceAndLand(MotionOwner& owner, MotionState& state, float progress, const MotionNumbers& numbers)
	{
		LastProgress& last = static_cast<LastProgress&>(state);
		if (progress == last.t) return;
		float lastProgress = last.t;
		last.t = progress;

		owner.GetTurner()->AimAtTarget(0.0f);
		LandAtReach(owner, numbers.reach, numbers.maxStep, progress, lastProgress);
	}

	void KeepFace(MotionOwner&, MotionState&) {}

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
