#pragma once
#include <string>

class GameObject;
class BodyMotor;

namespace TargetMoves
{
	void MoveForward(BodyMotor& body, float distance);
	void Orbit(BodyMotor& body, const GameObject& target, float arcLength);
	void TurnToward(BodyMotor& body, const GameObject& target, float maxDegrees, float yawOffset);
	float Distance(const BodyMotor& body, const GameObject& target);

	struct Tracking
	{
		float degreesPerFrame = 6.0f;
		float windUpYawOffset = 45.6f;
	};
	Tracking ReadTracking(const std::string& actorFile);
}
