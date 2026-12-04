#pragma once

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
}
