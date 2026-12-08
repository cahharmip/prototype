#include "BodyMotor.h"
#include "../../../Engine/Core/GameObject.h"
#include "../../../Engine/Component/CameraComponent.h"
#include "../../GameObject/ArenaMover.h"
#include <cmath>

void BodyMotor::ReadMove(InputAxisValue axis)
{
	if (m_scripted)
	{
		m_moveDir = m_scriptedMove;
		return;
	}
	const float yawDeg = m_camera != nullptr ? m_camera->m_yaw : GetYaw();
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

DirectX::XMFLOAT2 BodyMotor::GetLocalMoveDir() const
{
	const float yawRad = DirectX::XMConvertToRadians(GetYaw());
	const DirectX::XMFLOAT3& d = m_moveDir;
	const float right = d.x * -cosf(yawRad) + d.z * sinf(yawRad);
	const float forward = d.x * sinf(yawRad) + d.z * cosf(yawRad);
	return { right, forward };
}

void BodyMotor::TurnToward(float targetYawDeg, float deltaTime, float speed)
{
	using namespace DirectX;
	const float t = 1.0f - expf(-speed * deltaTime);
	const XMVECTOR from = XMQuaternionRotationRollPitchYaw(0.0f, XMConvertToRadians(GetYaw()), 0.0f);
	const XMVECTOR to = XMQuaternionRotationRollPitchYaw(0.0f, XMConvertToRadians(targetYawDeg), 0.0f);
	XMFLOAT4 q;
	XMStoreFloat4(&q, XMQuaternionSlerp(from, to, t));
	TurnTo(XMConvertToDegrees(2.0f * atan2f(q.y, q.w)));
}

void BodyMotor::TurnTowardLockTarget(float deltaTime, float speed)
{
	if (!m_lockedOn || m_lockTarget == nullptr) return;
	const DirectX::XMFLOAT3 pos = GetPosition();
	const DirectX::XMFLOAT3 targetPos = m_lockTarget->transform->GetPosition();
	TurnToward(DirectX::XMConvertToDegrees(atan2f(targetPos.x - pos.x, targetPos.z - pos.z)), deltaTime, speed);
}

float BodyMotor::GetDistanceToLockTarget() const
{
	if (m_lockTarget == nullptr) return 0.0f;
	const DirectX::XMFLOAT3 pos = GetPosition();
	const DirectX::XMFLOAT3 targetPos = m_lockTarget->transform->GetPosition();
	const float dx = targetPos.x - pos.x;
	const float dz = targetPos.z - pos.z;
	return sqrtf(dx * dx + dz * dz);
}

void BodyMotor::BeginDecide()
{
	m_deciding = true;
	m_decidedPosition = owner->transform->GetPosition();
	m_decidedYaw = owner->transform->GetRotation().y;
}

void BodyMotor::MoveTo(const DirectX::XMFLOAT3& wanted)
{
	if (!m_deciding)
	{
		ArenaMover::Move(owner, wanted);
		return;
	}
	m_decidedPosition = ArenaMover::Resolve(owner, m_decidedPosition, wanted);
}

void BodyMotor::TurnTo(float yawDegrees)
{
	if (m_deciding)
	{
		m_decidedYaw = yawDegrees;
		return;
	}
	DirectX::XMFLOAT3 rot = owner->transform->GetRotation();
	rot.y = yawDegrees;
	owner->transform->SetRotation(rot);
}

DirectX::XMFLOAT3 BodyMotor::GetPosition() const
{
	return m_deciding ? m_decidedPosition : owner->transform->GetPosition();
}

float BodyMotor::GetYaw() const
{
	return m_deciding ? m_decidedYaw : owner->transform->GetRotation().y;
}

void BodyMotor::ApplyDecided()
{
	if (!m_deciding) return;
	m_deciding = false;
	owner->transform->SetPosition(m_decidedPosition);
	DirectX::XMFLOAT3 rot = owner->transform->GetRotation();
	rot.y = m_decidedYaw;
	owner->transform->SetRotation(rot);
}
