#include "ArenaMover.h"
#include "../../Engine/Core/GameObject.h"

bool ArenaMover::Move(GameObject* who, const DirectX::XMFLOAT3& wanted)
{
	if (who == nullptr) return false;
	if (ArenaMover* mover = who->GetComponent<ArenaMover>()) return mover->MoveTo(wanted);
	who->transform->SetPosition(wanted);
	return false;
}

DirectX::XMFLOAT3 ArenaMover::Resolve(GameObject* who, const DirectX::XMFLOAT3& from, const DirectX::XMFLOAT3& wanted)
{
	DirectX::XMFLOAT3 feet = from;
	const ArenaMover* mover = who != nullptr ? who->GetComponent<ArenaMover>() : nullptr;
	if (mover == nullptr || !mover->Slide(feet, wanted)) feet = wanted;
	return feet;
}

bool ArenaMover::MoveTo(const DirectX::XMFLOAT3& wanted)
{
	DirectX::XMFLOAT3 feet = owner->transform->GetPosition();
	if (!Slide(feet, wanted))
	{
		owner->transform->SetPosition(wanted);
		return false;
	}
	const bool changed = m_lastSlideChanged;
	owner->transform->SetPosition(feet);
	return changed;
}

bool ArenaMover::Slide(DirectX::XMFLOAT3& feet, const DirectX::XMFLOAT3& wanted) const
{
	if (m_arenaMesh == nullptr || m_tuning == nullptr || m_body == nullptr || !m_tuning->isOn) return false;
	const StaticCollisionMesh::Cylinder shape{ m_body->radius, m_tuning->stepHeight, m_body->height, m_tuning->skin, m_tuning->maxSlides };
	m_lastSlideChanged = m_arenaMesh->MoveCylinder(feet, wanted, shape);
	return true;
}
