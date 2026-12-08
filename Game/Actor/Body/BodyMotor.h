#pragma once
#include "../../../Engine/Component/Component.h"
#include "../Runtime/InputActions.h"
#include <DirectXMath.h>

class CameraComponent;
class GameObject;

class BodyMotor : public Component
{
public:
	void SetCamera(const CameraComponent* camera) { m_camera = camera; }
	void SetLockTarget(GameObject* target) { m_lockTarget = target; }
	GameObject* GetLockTarget() const { return m_lockTarget; }
	bool IsLockedOn() const { return m_lockedOn; }
	void ToggleLockOn() { if (m_lockTarget != nullptr) m_lockedOn = !m_lockedOn; }
	bool UseStrafe() const { return m_lockedOn && m_lockTarget != nullptr; }

	void SetScripted(bool scripted, DirectX::XMFLOAT3 move) { m_scripted = scripted; m_scriptedMove = move; }
	bool IsScripted() const { return m_scripted; }
	DirectX::XMFLOAT3 GetScriptedMove() const { return m_scriptedMove; }

	void ReadMove(InputAxisValue axis);
	DirectX::XMFLOAT3 GetMoveDir() const { return m_moveDir; }
	bool IsMoveHeld() const { return m_moveDir.x * m_moveDir.x + m_moveDir.z * m_moveDir.z > 0.0f; }
	DirectX::XMFLOAT2 GetLocalMoveDir() const;

	void TurnToward(float targetYawDeg, float deltaTime, float speed);
	void TurnTowardLockTarget(float deltaTime, float speed);
	float GetDistanceToLockTarget() const;

	void BeginDecide();
	void MoveTo(const DirectX::XMFLOAT3& wanted);
	void TurnTo(float yawDegrees);
	DirectX::XMFLOAT3 GetPosition() const;
	float GetYaw() const;
	void ApplyDecided();

private:
	const CameraComponent* m_camera = nullptr;
	GameObject* m_lockTarget = nullptr;
	bool m_lockedOn = true;
	bool m_scripted = false;
	DirectX::XMFLOAT3 m_scriptedMove{ 0.0f, 0.0f, 0.0f };
	DirectX::XMFLOAT3 m_moveDir{ 0.0f, 0.0f, 0.0f };
	bool m_deciding = false;
	DirectX::XMFLOAT3 m_decidedPosition{ 0.0f, 0.0f, 0.0f };
	float m_decidedYaw = 0.0f;
};
