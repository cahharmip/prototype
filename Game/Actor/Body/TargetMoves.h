#pragma once
#include <string>

class GameObject;

// Moves of a body toward or round a target, for any actor whose Tasks chase one (the boss's run-in, its strafe, its
// tracking). Every step goes through the one StageMover, so the stage's walls hold; the turn writes the rotation.
namespace TargetMoves
{
	// along the body's facing (so a run curves while it turns)
	void MoveForward(GameObject& body, float distance);
	// round the target on a circle, keeping the distance: + = to the body's right while it faces the target
	void Orbit(GameObject& body, const GameObject& target, float arcLength);
	// toward the target the shortest way round, at most maxDegrees this call; yawOffset aims that much to one side
	void TurnToward(GameObject& body, const GameObject& target, float maxDegrees, float yawOffset);
	// on the ground plane
	float Distance(const GameObject& body, const GameObject& target);

	// how a body turns while it tracks its target: the actor file's "tracking" section (no section: these numbers)
	struct Tracking
	{
		float degreesPerFrame = 6.0f;   // the most it turns toward the target in one tick
		float windUpYawOffset = 45.6f;  // a wind-up aims this far to one side (the slam lands -45.6 deg off the facing)
	};
	Tracking ReadTracking(const std::string& actorFile); // problems are logged with the file's name
}
