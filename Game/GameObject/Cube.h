#pragma once
#include "../../GameObject/GameObject.h"

class Cube : public GameObject
{
public:
	Cube();

	void Init(ID3D11Device* device) override;
	void Update(float deltatime) override;
private:
	Mesh* m_mesh = nullptr;
};