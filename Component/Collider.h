#pragma once
#include <memory>
#include <vector>
#include "Component.h"
#include "BaseCollider.h"
#include "SphereCollider.h"
#include "CapsuleCollider.h"
#include "ContactTracker.h"
#include "HitData.h"
#include <functional>

class Collider : public Component
{
enum Type
{
	PLAYER,
	ENEMY
};

public:
	void Init(ID3D11Device* device) override;
	void Update(float deltatime) override;

	//TODO: Add LayerMask instead of name
	SphereCollider* AddSphereCollider(std::string name, DirectX::XMMATRIX center, float radius, DirectX::XMFLOAT3 offset = {}, bool enabled = true);
	CapsuleCollider* AddCapsuleCollider(std::string name, DirectX::XMMATRIX center, float radius, float halfHeight, DirectX::XMFLOAT3 localAxis, DirectX::XMFLOAT3 offset = {}, bool enabled = true);

	using OnProcessHitResult = std::function<HitResult(std::vector<HitInfo>)>;
	void SetOnProcessHitResult(OnProcessHitResult processor) { onProcessHitResult = processor; }
	void RegisterHitInfo(HitInfo info) { m_hit_info.push_back(info); }
	HitResult ProcessHitResult();

	const std::vector<std::unique_ptr<BaseCollider>>& GetAllCollider();
	ContactTracker<Collider>& GetContactTracker() { return m_contact_tracker; }
	bool IsHitNow() { return m_hit_info.size() > 0; }
private:
	OnProcessHitResult onProcessHitResult = nullptr;
	std::vector<HitInfo> m_hit_info;
	std::vector<std::unique_ptr<BaseCollider>> m_collider_list;
	ContactTracker<Collider> m_contact_tracker;
};