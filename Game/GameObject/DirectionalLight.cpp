#include "DirectionalLight.h"
#include "../../Engine/Component/LightComponent.h"

DirectionalLight::DirectionalLight()
{
	m_light = AddComponent<LightComponent>();
}

void DirectionalLight::Init(ID3D11Device* device)
{
	//Setup Directional light
	transform->SetRotation(70.0f, 0.0f, 0.0f);
	GameObject::Init(device);
}