#include "BendRoles.h"
#include <cmath>

namespace
{
	// lean the way the blow carries the body
	DirectX::XMVECTOR Tip(const BendInput& input)
	{
		return input.turn(input.worldAxis, input.degrees * input.share);
	}

	// turn about the vertical with a side blow only (towardRight is ~0 for a straight one). Turning about +y takes +z
	// toward +x, the body's left: a push toward its right turns it the other way, so the shoulders go with the blow
	DirectX::XMVECTOR Twist(const BendInput& input)
	{
		return input.turn(input.worldUp, -input.degrees * input.lean->towardRight * input.share);
	}

	// whip away: turned away by the side share, the chin tipped the way of the push by the front / back share
	DirectX::XMVECTOR Snap(const BendInput& input)
	{
		return DirectX::XMQuaternionMultiply(
			input.turn(input.worldAxis, input.degrees * std::fabs(input.lean->towardBack) * input.share),
			input.turn(input.worldUp, -input.degrees * input.lean->towardRight * input.share));
	}

	struct RoleEntry { const char* id; BendRole role; };
	const RoleEntry kRoles[] = {
		{ "tip", &Tip },
		{ "twist", &Twist },
		{ "snap", &Snap },
	};
}

BendRole BendRoles::Find(const std::string& id)
{
	for (const RoleEntry& entry : kRoles) if (id == entry.id) return entry.role;
	return nullptr;
}
