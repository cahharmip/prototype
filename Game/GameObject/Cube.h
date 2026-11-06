#pragma once
#include "../../Engine/Core/GameObject.h"
#include "../../Engine/Component/MeshRenderer.h"

class Cube : public GameObject
{
public:
	Cube();

	void Init(ID3D11Device* device) override;
	void Update(float deltatime) override;
private:
	MeshRenderer* m_mesh = nullptr;
};