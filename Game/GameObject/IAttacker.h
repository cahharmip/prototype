#pragma once
#include <DirectXMath.h>
#include <cstdint>
#include <string>
class BaseCollider;
class GameObject;

class IAttacker
{
public:
	// who it is fighting now (its lock-on target), for a cue that tells that one something; null = nobody
	virtual GameObject* CurrentTarget() const { return nullptr; }
	virtual ~IAttacker() = default;
	virtual uint32_t GetAttackId() const = 0;
	virtual bool IsAttackCollider(const BaseCollider* collider) const = 0;
	virtual bool IsCounterAttack() const { return false; } //If attacker don't have counter move don't need to override it.
	// S2a: what the Status resolver (attack data: damage, stagger) and the Director's cue table (attack tag column)
	// key on, e.g. "enemy.attack_pattern1", "player.strike". Prefix "<who>." so a cue can match every attack of one side.
	virtual std::string AttackTag() const { return "unknown"; }
	// which side the strike comes from (-1 left, +1 right, 0 none): the camera's sideways kick follows it
	virtual float StrikeSide() const { return 0.0f; }
	// where the striking limb is now (the counter knee's wind pressure starts here); false = no such point
	virtual bool StrikePoint(DirectX::XMFLOAT3& out) const { (void)out; return false; }
};
