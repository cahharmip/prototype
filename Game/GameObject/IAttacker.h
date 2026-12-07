#pragma once
#include <DirectXMath.h>
#include <cstdint>
#include <string>
class BaseCollider;
class GameObject;

enum class SwingSide { Straight, Left, Right };
inline const char* SwingSideName(SwingSide s) { return s == SwingSide::Left ? "left" : s == SwingSide::Right ? "right" : "straight"; }
inline bool ParseSwingSide(const std::string& text, SwingSide& out)
{
	if (text == "straight") out = SwingSide::Straight;
	else if (text == "left") out = SwingSide::Left;
	else if (text == "right") out = SwingSide::Right;
	else return false;
	return true;
}

class IAttacker
{
public:
	virtual GameObject* CurrentTarget() const { return nullptr; }
	virtual ~IAttacker() = default;
	virtual uint32_t GetAttackId() const = 0;
	virtual bool IsAttackCollider(const BaseCollider* collider) const = 0;
	virtual bool IsCounterAttack() const { return false; }
	virtual std::string AttackTag() const { return "unknown"; }
	virtual float StrikeSide() const { return 0.0f; }
	virtual SwingSide CurrentSwing() const { return SwingSide::Straight; }
	virtual bool StrikePoint(DirectX::XMFLOAT3& out) const { (void)out; return false; }
};
