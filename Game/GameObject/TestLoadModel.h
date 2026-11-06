#pragma once
#include "../../Engine/Core/GameObject.h"
#include "../../Engine/Component/MeshRenderer.h"
#include "../../Engine/Component/SphereCollider.h"
#include "../../Engine/Component/Animator.h"
#include "../../Engine/Component/Skeleton.h"

class TestLoadModel : public GameObject
{
public:
	TestLoadModel();

	void Init(ID3D11Device* device) override;
	void Update(float deltaTime) override;

private:
	MeshRenderer* m_mesh = nullptr;
	SphereCollider* m_collider = nullptr;
	Animator* m_animator = nullptr;
	Skeleton* m_skeleton = nullptr;
	float m_moveSpeed = 1.0f;
};