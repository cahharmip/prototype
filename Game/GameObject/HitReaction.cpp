#include "HitReaction.h"
#include <algorithm>
#include <cfloat>
#include <cmath>

namespace
{
	const char* kKindKeys[] = { "flinch", "hurt", "countered" }; // Kind order
	const char* kFromKeys[] = { "front", "back", "left", "right" }; // From order
}

const char* HitReaction::KindName(Kind kind) { return kKindKeys[(int)kind]; }
const char* HitReaction::FromName(From from) { return kFromKeys[(int)from]; }

DirectX::XMFLOAT3 HitReaction::Push(DirectX::XMFLOAT3 attackerPos, DirectX::XMFLOAT3 victimPos, SwingSide side, float swingDegrees)
{
	const float dx = victimPos.x - attackerPos.x, dz = victimPos.z - attackerPos.z, len = sqrtf(dx * dx + dz * dz);
	const float fx = len > FLT_EPSILON ? dx / len : 0.0f, fz = len > FLT_EPSILON ? dz / len : 1.0f;
	// the attacker's right as it faces the victim: dir x up (the world is right-handed, the camera's LookAtRH)
	const float rx = -fz, rz = fx;
	// a blow from the left travels toward the attacker's right, one from the right toward its left
	const float sign = side == SwingSide::Left ? 1.0f : side == SwingSide::Right ? -1.0f : 0.0f;
	const float yaw = DirectX::XMConvertToRadians(sign * swingDegrees);
	return { fx * cosf(yaw) + rx * sinf(yaw), 0.0f, fz * cosf(yaw) + rz * sinf(yaw) };
}

HitReaction::Lean HitReaction::Read(DirectX::XMFLOAT3 push, float victimYawDegrees)
{
	Lean lean;
	lean.push = push;
	const float yaw = DirectX::XMConvertToRadians(victimYawDegrees);
	const float forwardX = sinf(yaw), forwardZ = cosf(yaw);
	const float rightX = -forwardZ, rightZ = forwardX; // forward x up, as in Push
	lean.towardBack = -(push.x * forwardX + push.z * forwardZ);
	lean.towardRight = push.x * rightX + push.z * rightZ;
	// pushed back = hit from the front; pushed to its right = hit from its left
	lean.weight[(int)From::Front] = (std::max)(0.0f, lean.towardBack);
	lean.weight[(int)From::Back] = (std::max)(0.0f, -lean.towardBack);
	lean.weight[(int)From::Left] = (std::max)(0.0f, lean.towardRight);
	lean.weight[(int)From::Right] = (std::max)(0.0f, -lean.towardRight);
	int strongest = 0;
	for (int from = 0; from < (int)From::Count; ++from)
	{
		lean.weight[from] *= lean.weight[from];
		if (lean.weight[from] > lean.weight[strongest]) strongest = from;
	}
	lean.from = (From)strongest;
	return lean;
}
