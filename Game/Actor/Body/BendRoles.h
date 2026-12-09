#pragma once
#include "../../GameObject/HitReaction.h"
#include <DirectXMath.h>
#include <functional>
#include <string>

struct BendInput
{
	const HitReaction::Lean* lean = nullptr;
	HitReaction::Type kind = HitReaction::Type::Flinch;
	float degrees = 0.0f;
	float share = 1.0f;
	DirectX::XMVECTOR worldAxis{};
	DirectX::XMVECTOR worldUp{};
	std::function<DirectX::XMVECTOR(DirectX::XMVECTOR axisWorld, float degrees)> turn;
};

using BendRole = DirectX::XMVECTOR (*)(const BendInput& input);

namespace BendRoles
{
	BendRole Find(const std::string& id);
}
