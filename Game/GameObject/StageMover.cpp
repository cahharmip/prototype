#include "StageMover.h"
#include "../../Engine/Core/GameObject.h"

bool StageMover::Move(GameObject* who, const DirectX::XMFLOAT3& wanted)
{
	if (who == nullptr) return false;
	if (StageMover* mover = who->GetComponent<StageMover>()) return mover->MoveTo(wanted);
	who->transform->SetPosition(wanted);
	return false;
}

bool StageMover::MoveTo(const DirectX::XMFLOAT3& wanted)
{
	if (m_stage == nullptr || m_tuning == nullptr || m_body == nullptr || !m_tuning->isOn)
	{
		owner->transform->SetPosition(wanted);
		return false;
	}
	const StaticCollisionMesh::Cylinder shape{ m_body->radius, m_tuning->stepHeight, m_body->height, m_tuning->skin, m_tuning->maxSlides };
	DirectX::XMFLOAT3 feet = owner->transform->GetPosition();
	const bool changed = m_stage->MoveCylinder(feet, wanted, shape);
	owner->transform->SetPosition(feet);
	return changed;
}
