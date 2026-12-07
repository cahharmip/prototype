#include "BendRoles.h"
#include <cmath>

namespace
{
	DirectX::XMVECTOR Tip(const BendInput& input)
	{
		return input.turn(input.worldAxis, input.degrees * input.share);
	}

	DirectX::XMVECTOR Twist(const BendInput& input)
	{
		return input.turn(input.worldUp, -input.degrees * input.lean->towardRight * input.share);
	}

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
