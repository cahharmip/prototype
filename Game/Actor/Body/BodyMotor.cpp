#include "BodyMotor.h"
#include "../../../Engine/Core/GameObject.h"
#include "../../../Engine/Component/CameraComponent.h"
#include <cmath>

void BodyMotor::ReadMove(InputAxisValue axis)
{
	if (m_scripted)
	{
		m_moveDir = m_scriptedMove;
		return;
	}
	// camera relative: up = the camera's forward. Right-handed, Y-up: forward = (sin, 0, cos), right = (-cos, 0, sin)
	const float yawDeg = m_camera != nullptr ? m_camera->m_yaw : owner->transform->GetRotation().y;
	const float camYawRad = DirectX::XMConvertToRadians(yawDeg);
	const DirectX::XMFLOAT3 camForward{ sinf(camYawRad), 0.0f, cosf(camYawRad) };
	const DirectX::XMFLOAT3 camRight{ -cosf(camYawRad), 0.0f, sinf(camYawRad) };

	DirectX::XMFLOAT3 dir{ camForward.x * axis.y + camRight.x * axis.x, 0.0f, camForward.z * axis.y + camRight.z * axis.x };
	const float lenSq = dir.x * dir.x + dir.z * dir.z;
	if (lenSq > 1e-6f)
	{
		const float invLen = 1.0f / sqrtf(lenSq);
		dir.x *= invLen;
		dir.z *= invLen;
	}
	else dir = { 0.0f, 0.0f, 0.0f };
	m_moveDir = dir;
}

// x = to the body's right, y = forward (rot.y = 0 faces +Z; right = (-cos, 0, sin) as in ReadMove)
DirectX::XMFLOAT2 BodyMotor::LocalMoveDir() const
{
	const float yawRad = DirectX::XMConvertToRadians(owner->transform->GetRotation().y);
	const DirectX::XMFLOAT3& d = m_moveDir;
	const float right = d.x * -cosf(yawRad) + d.z * sinf(yawRad);
	const float forward = d.x * sinf(yawRad) + d.z * cosf(yawRad);
	return { right, forward };
}

// Both yaws as rotations about Y, quaternion slerp takes the short way round. t = 1 - e^(-speed * dt): the same
// turn over time at any frame rate, fast at first, easing into the target.
void BodyMotor::TurnToward(float targetYawDeg, float deltaTime, float speed)
{
	using namespace DirectX;
	XMFLOAT3 rot = owner->transform->GetRotation();
	const float t = 1.0f - expf(-speed * deltaTime);
	const XMVECTOR from = XMQuaternionRotationRollPitchYaw(0.0f, XMConvertToRadians(rot.y), 0.0f);
	const XMVECTOR to = XMQuaternionRotationRollPitchYaw(0.0f, XMConvertToRadians(targetYawDeg), 0.0f);
	XMFLOAT4 q;
	XMStoreFloat4(&q, XMQuaternionSlerp(from, to, t));
	rot.y = XMConvertToDegrees(2.0f * atan2f(q.y, q.w)); // yaw back out of a rotation about Y: q = (0, sin(y/2), 0, cos(y/2))
	owner->transform->SetRotation(rot);
}

void BodyMotor::TurnTowardLockTarget(float deltaTime, float speed)
{
	if (!m_lockedOn || m_lockTarget == nullptr) return;
	const DirectX::XMFLOAT3 pos = owner->transform->GetPosition();
	const DirectX::XMFLOAT3 targetPos = m_lockTarget->transform->GetPosition();
	TurnToward(DirectX::XMConvertToDegrees(atan2f(targetPos.x - pos.x, targetPos.z - pos.z)), deltaTime, speed);
}

float BodyMotor::DistanceToLockTarget() const
{
	if (m_lockTarget == nullptr) return 0.0f;
	const DirectX::XMFLOAT3 pos = owner->transform->GetPosition();
	const DirectX::XMFLOAT3 targetPos = m_lockTarget->transform->GetPosition();
	const float dx = targetPos.x - pos.x;
	const float dz = targetPos.z - pos.z;
	return sqrtf(dx * dx + dz * dz);
}
