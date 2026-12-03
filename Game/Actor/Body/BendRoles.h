#pragma once
#include "../../GameObject/HitReaction.h"
#include <DirectXMath.h>
#include <functional>
#include <string>

// What kind of turn one bone of the bone bend does. A role gets the blow and the bone's own numbers and returns the
// bone's rotation offset; `turn` makes a world axis plus degrees into a rotation in the bone's parent space, with the
// bend's ease already on the degrees. A new role is one function and one line in BendRoles.cpp.
struct BendInput
{
	const HitReaction::Lean* lean = nullptr;
	HitReaction::Kind kind = HitReaction::Kind::Flinch;
	float degrees = 0.0f;                  // the bone's table blended by the blow's direction, for this kind
	float share = 1.0f;                    // how much of it this bone takes
	DirectX::XMVECTOR worldAxis{};         // up x push: tipping about it leans the way the blow carries the body
	DirectX::XMVECTOR worldUp{};
	std::function<DirectX::XMVECTOR(DirectX::XMVECTOR axisWorld, float degrees)> turn;
};

using BendRole = DirectX::XMVECTOR (*)(const BendInput& input);

namespace BendRoles
{
	// null = no role by that name
	BendRole Find(const std::string& id);
}
