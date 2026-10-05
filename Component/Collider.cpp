#include "Collider.h"

void Collider::Init(ID3D11Device* device)
{
}

void Collider::Update(float deltatime)
{
	for (auto& collider : m_collider_list)
	{
		collider->Update(deltatime);
	}
}

SphereCollider* Collider::AddSphereCollider(std::string name, DirectX::XMMATRIX center, float radius, DirectX::XMFLOAT3 offset, bool enabled)
{
	std::unique_ptr<SphereCollider> col = std::make_unique<SphereCollider>();
	col->owner = owner;
	col->SetEnable(enabled);
	col->SetCenter(center);
	col->SetRadius(radius);
	col->SetCenterOffset(offset); //TODO: receive Float3 which don't know it offset transform, rotation or scale

	SphereCollider* sphereCol = col.get();
	m_collider_list.push_back(std::move(col));
	sphereCol->GetContactTracker().AddOnHit(
		[this, sphereCol](BaseCollider* hitCol) {
			HitInfo info(sphereCol, hitCol, { 0, 0, 0 }, { 0, 0, 0 }); //TODO: make the hit position and direction info
			RegisterHitInfo(info);
		}
	);

	return sphereCol;
}

CapsuleCollider* Collider::AddCapsuleCollider(std::string name, DirectX::XMMATRIX center, float radius, float halfHeight, DirectX::XMFLOAT3 localAxis, DirectX::XMFLOAT3 offset, bool enabled)
{
	std::unique_ptr<CapsuleCollider> col = std::make_unique<CapsuleCollider>();
	col->owner = owner;
	col->SetEnable(enabled);
	col->SetCenter(center);
	col->SetRadius(radius);
	col->SetHalfHeight(halfHeight);
	col->SetLocalAxis(localAxis);
	col->SetCenterOffset(offset);

	CapsuleCollider* capsuleRaw = col.get();
	m_collider_list.push_back(std::move(col));
	capsuleRaw->GetContactTracker().AddOnHit(
		[this, capsuleRaw](BaseCollider* hitCol) {
			HitInfo info(capsuleRaw, hitCol, { 0, 0, 0 }, { 0, 0, 0 }); //TODO: make the hit position and direction info
			RegisterHitInfo(info);
		}
	);

	return capsuleRaw;
}

HitResult Collider::ProcessHitResult()
{
	if (m_hit_info.size() == 0) return {};

	if (onProcessHitResult == nullptr)
	{
		m_hit_info.clear();
		return {};
	}

	auto result = onProcessHitResult(m_hit_info);
	m_hit_info.clear();
	return result;
}

const std::vector<std::unique_ptr<BaseCollider>>& Collider::GetAllCollider()
{
	return m_collider_list;
}
