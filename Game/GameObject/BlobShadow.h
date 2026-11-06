#pragma once
#include "../../Engine/Core/GameObject.h"
#include "../../Engine/Component/MeshRenderer.h"

class BlobShadow : public GameObject
{
public:
	void Init(ID3D11Device* device) override;
	void Update(float deltaTime) override;
	void SetTarget(GameObject* target) { m_target = target; }
private:
	MeshRenderer* m_mesh = nullptr;
	GameObject* m_target = nullptr;
};
