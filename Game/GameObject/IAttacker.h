#pragma once
#include <DirectXMath.h>
#include <cstdint>
#include <string>
class BaseCollider;
class GameObject;

// Which side of the attacker a blow comes from, as attack data says it ("side": "left" | "right" | "straight").
// A left hook comes from the left and carries the victim toward the attacker's right; a jab, a cross or a knee is
// straight: it only drives the victim away. Not the arm (StrikeSide): a jab and a left hook are both the left fist.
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
	// the side of the attack running now: the victim's reaction leans and slides the way the blow carries it
	virtual SwingSide CurrentSwing() const { return SwingSide::Straight; }
	// where the striking limb is now (the counter knee's wind pressure starts here); false = no such point
	virtual bool StrikePoint(DirectX::XMFLOAT3& out) const { (void)out; return false; }
};
