#pragma once
#include "../../../Engine/Component/Component.h"
#include "../Runtime/InputActions.h"
#include <DirectXMath.h>

class CameraComponent;
class GameObject;

// What a fighter's body can do whatever state it is in: read where the stick points on screen, hold a lock-on
// target, turn. Tasks call it (D-10: the Task owns enter / update / exit; this is the body they act on), so the
// turning and the camera-relative move live once, not in every Task. Its numbers (turn speeds, move speed) are
// NOT here: each Task passes its own tuning, the move speed is the actor's "moveSpeed" attribute (Q-01).
// Ported from the legacy Player (ReadInput, UpdateLockOn, TurnToward*, LocalMoveDir), same float operations, so
// the headless logs match.
class BodyMotor : public Component
{
public:
	void SetCamera(const CameraComponent* camera) { m_camera = camera; }
	void SetLockTarget(GameObject* target) { m_lockTarget = target; }
	GameObject* LockTarget() const { return m_lockTarget; }
	bool IsLockedOn() const { return m_lockedOn; }
	void ToggleLockOn() { if (m_lockTarget != nullptr) m_lockedOn = !m_lockedOn; }
	// locked on to a target that exists: the strafe blend space, the step-in assist, facing the target
	bool UseStrafe() const { return m_lockedOn && m_lockTarget != nullptr; }

	// Scripted (title, intro): the brain is off and the body moves along `move` (world, length 1 or 0) as if it were
	// held, through the same states (so it runs, turns, stops exactly as with the stick).
	void SetScripted(bool scripted, DirectX::XMFLOAT3 move) { m_scripted = scripted; m_scriptedMove = move; }
	bool IsScripted() const { return m_scripted; }
	DirectX::XMFLOAT3 ScriptedMove() const { return m_scriptedMove; }

	// once per tick, before the behavior: the move axis turned into a world direction from the camera's yaw
	void ReadMove(InputAxisValue axis);
	DirectX::XMFLOAT3 MoveDir() const { return m_moveDir; } // world, length 1, or 0 = no direction
	bool IsMoveHeld() const { return m_moveDir.x * m_moveDir.x + m_moveDir.z * m_moveDir.z > 0.0f; }
	DirectX::XMFLOAT2 LocalMoveDir() const; // the move seen from the body: (right, forward)

	// Slerp the yaw toward a target yaw. speed = 1/s of an exponential approach (frame-rate independent)
	void TurnToward(float targetYawDeg, float deltaTime, float speed);
	void TurnTowardLockTarget(float deltaTime, float speed); // nothing if not locked on
	float DistanceToLockTarget() const;

private:
	const CameraComponent* m_camera = nullptr;
	GameObject* m_lockTarget = nullptr;
	bool m_lockedOn = true; // the fight starts locked on (legacy default)
	bool m_scripted = false;
	DirectX::XMFLOAT3 m_scriptedMove{ 0.0f, 0.0f, 0.0f };
	DirectX::XMFLOAT3 m_moveDir{ 0.0f, 0.0f, 0.0f };
};
