#pragma once
#include <cstdint>
class BaseCollider;

class IAttacker
{
public:
	virtual ~IAttacker() = default;
	virtual uint32_t GetAttackId() const = 0;
	virtual bool IsAttackCollider(const BaseCollider* collider) const = 0;
	virtual bool IsCounterAttack() const { return false; } //If attacker don't have counter move don't need to override it.
};