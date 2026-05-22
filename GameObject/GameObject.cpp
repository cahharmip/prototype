#include "GameObject.h"

GameObject::GameObject()
{
	transform = AddComponent<Transform>();
}

void GameObject::Init(ID3D11Device* device)
{
	for (auto& component : m_components)
	{
		component->Init(device);
	}
}

void GameObject::Update(float deltaTime)
{
	for (auto& component : m_components)
	{
		component->Update(deltaTime);
	}
}