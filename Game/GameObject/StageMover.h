#pragma once
#include "../../Engine/Component/Component.h"
#include "../../Engine/Core/StaticCollisionMesh.h"
#include "StageCollisionTuning.h"
#include <DirectXMath.h>

class GameObject;

struct StageBody
{
	float radius = 0.7f;
	float height = 1.8f;
};

class StageMover : public Component
{
public:
	void SetStage(const StaticCollisionMesh* stage, const StageCollisionTuning* tuning, const StageBody* body)
	{
		m_stage = stage;
		m_tuning = tuning;
		m_body = body;
	}
	static bool Move(GameObject* who, const DirectX::XMFLOAT3& wanted);

private:
	bool MoveTo(const DirectX::XMFLOAT3& wanted);
	const StaticCollisionMesh* m_stage = nullptr;
	const StageCollisionTuning* m_tuning = nullptr;
	const StageBody* m_body = nullptr;
};
