#pragma once
#include "../pch.h"

class BaseCollider;
class Collider;
class GameObject;

enum class HitType
{
	None,
	Normal,
	Absorbed,
	Counter,
	PerfectDodge
};

struct HitInfo
{
	BaseCollider* owner;
	BaseCollider* collide;
	DirectX::XMFLOAT3 contactPoint;
	DirectX::XMFLOAT3 direction;
};

struct HitResult
{
	GameObject* attacker;
	GameObject* victim;
	HitType type = HitType::None;
	DirectX::XMFLOAT3 hitDirection{}; // which way the striking collider was moving (world, not normalized; 0 = unknown)
};