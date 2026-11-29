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
	// victim's classification (S2a): false = it is already reacting (hurt, countered), so the hit adds no stagger
	bool staggerable = true;
	// the flat world direction the blow carries the victim (the victim works it out: where the attacker stands and
	// which way the blow travels). Zero = the victim gave none: straight from the attacker to the victim
	DirectX::XMFLOAT3 direction{};
};