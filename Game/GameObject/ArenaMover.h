#pragma once
#include "../../Engine/Component/Component.h"
#include "../../Engine/Core/StaticCollisionMesh.h"
#include "ArenaCollisionTuning.h"
#include <DirectXMath.h>

class GameObject;

struct ArenaCollider
{
	float radius = 0.7f;
	float height = 1.8f;
};

class ArenaMover : public Component
{
public:
	void SetArena(const StaticCollisionMesh* stage, const ArenaCollisionTuning* tuning, const ArenaCollider* body)
	{
		m_arenaMesh = stage;
		m_tuning = tuning;
		m_body = body;
	}
	static bool Move(GameObject* who, const DirectX::XMFLOAT3& wanted);
	static DirectX::XMFLOAT3 Resolve(GameObject* who, const DirectX::XMFLOAT3& from, const DirectX::XMFLOAT3& wanted);

private:
	bool MoveTo(const DirectX::XMFLOAT3& wanted);
	bool Slide(DirectX::XMFLOAT3& feet, const DirectX::XMFLOAT3& wanted) const;
	mutable bool m_lastSlideChanged = false;
	const StaticCollisionMesh* m_arenaMesh = nullptr;
	const ArenaCollisionTuning* m_tuning = nullptr;
	const ArenaCollider* m_body = nullptr;
};
