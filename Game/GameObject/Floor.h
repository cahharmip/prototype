#pragma once
#include "../../Engine/Core/GameObject.h"
#include "../../Engine/Component/MeshRenderer.h"

class Floor : public GameObject
{
public:
	void Init(ID3D11Device* device) override;
private:
	MeshRenderer* m_mesh = nullptr;
};
