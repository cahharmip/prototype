#pragma once
#include <string>

class GameObject;

namespace TargetMoves
{
	void MoveForward(GameObject& body, float distance);
	void Orbit(GameObject& body, const GameObject& target, float arcLength);
	void TurnToward(GameObject& body, const GameObject& target, float maxDegrees, float yawOffset);
	float Distance(const GameObject& body, const GameObject& target);

	struct Tracking
	{
		float degreesPerFrame = 6.0f;
		float windUpYawOffset = 45.6f;
	};
	Tracking ReadTracking(const std::string& actorFile);
}
