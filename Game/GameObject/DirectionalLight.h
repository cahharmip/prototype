#pragma once
#include "../../Engine/Core/GameObject.h"

class LightComponent;

class DirectionalLight : public GameObject
{
public:
	DirectionalLight();

	void Init(ID3D11Device* device) override;
private:
	LightComponent* m_light = nullptr;
};