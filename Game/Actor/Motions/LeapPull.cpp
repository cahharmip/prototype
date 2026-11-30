#include "../Runtime/Motion.h"
#include "../../../Engine/Core/GameObject.h"
#include "../../GameObject/StageMover.h"
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <memory>

// The leap's flight: the clip leaps in place, so the body is pulled to the target over the flight window. Every frame
// it covers the share of what is LEFT of the gap that the flight curve covers since the last frame, re-measured each
// frame, so it lands `reach` from the target on the window's end even if the target moves. It never pulls backward.
// Held (MotionDef::held): t stays 1 after the window, so the frame that steps past it closes whatever is left.
namespace
{
	// how much of the flight is done (0..1) at the last frame it moved
	struct FlightDone : MotionState
	{
		float eased = 0.0f;
	};
	std::unique_ptr<MotionState> NewFlightDone() { return std::make_unique<FlightDone>(); }

	void Pull(MotionOwner& owner, MotionState& state, float t, const MotionNumbers& numbers)
	{
		const GameObject* target = owner.MotionTarget();
		if (target == nullptr) return;
		FlightDone& done = static_cast<FlightDone&>(state);
		const float eased = t * t * (3.0f - 2.0f * t); // the clip's root travel was authored on a smoothstep
		if (eased <= done.eased) return; // windup, hit stop, or already landed
		const float share = done.eased >= 1.0f ? 1.0f : (eased - done.eased) / (1.0f - done.eased);
		done.eased = eased;
		GameObject& body = owner.MovedBody();
		DirectX::XMFLOAT3 pos = body.transform->GetPosition();
		const DirectX::XMFLOAT3 targetPos = target->transform->GetPosition();
		const float dx = targetPos.x - pos.x;
		const float dz = targetPos.z - pos.z;
		const float distance = sqrtf(dx * dx + dz * dz);
		if (distance < FLT_EPSILON) return;
		const float step = (std::max)(0.0f, distance - numbers.reach) * share; // never pulls it backward
		pos.x += dx / distance * step;
		pos.z += dz / distance * step;
		StageMover::Move(&body, pos);
	}

	// a new leap starts its flight from nothing done
	void Forget(MotionOwner&, MotionState& state) { static_cast<FlightDone&>(state).eased = 0.0f; }
}

MotionDef MakeLeapPullMotion()
{
	MotionDef d;
	d.description = "Pulls the body to the reach over the window, on the leap's smoothstep flight curve; what is left closes on the first frame past it.";
	d.reads = { MotionNumber::Reach };
	d.newState = &NewFlightDone;
	d.apply = &Pull;
	d.reset = &Forget;
	d.held = true;
	return d;
}
