#include "../Runtime/Motion.h"
#include "../../../Engine/Core/GameObject.h"
#include "../../GameObject/ArenaMover.h"
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <memory>

namespace
{
	struct FlightDone : MotionState
	{
		float eased = 0.0f;
	};
	std::unique_ptr<MotionState> NewFlightDone() { return std::make_unique<FlightDone>(); }

	void Pull(MotionOwner& owner, MotionState& state, float t, const MotionNumbers& numbers)
	{
		const GameObject* target = owner.GetMotionTarget();
		if (target == nullptr) return;
		FlightDone& done = static_cast<FlightDone&>(state);
		const float eased = t * t * (3.0f - 2.0f * t);
		if (eased <= done.eased) return;
		const float share = done.eased >= 1.0f ? 1.0f : (eased - done.eased) / (1.0f - done.eased);
		done.eased = eased;
		GameObject& body = owner.GetMovedBody();
		DirectX::XMFLOAT3 pos = body.transform->GetPosition();
		const DirectX::XMFLOAT3 targetPos = target->transform->GetPosition();
		const float dx = targetPos.x - pos.x;
		const float dz = targetPos.z - pos.z;
		const float distance = sqrtf(dx * dx + dz * dz);
		if (distance < FLT_EPSILON) return;
		const float step = (std::max)(0.0f, distance - numbers.reach) * share;
		pos.x += dx / distance * step;
		pos.z += dz / distance * step;
		ArenaMover::Move(&body, pos);
	}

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
