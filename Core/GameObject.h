#pragma once
#include "../../pch.h"
#include "../Component/Transform.h"
#include "../Component/Mesh.h"
#include "../Component/LightComponent.h"
#include <memory>

class GameObject
{
public:
	GameObject();

	template<typename T>
	T* AddComponent()
	{
		auto component = std::make_unique<T>();
		component->owner = this;
		T* ptr = component.get();
		m_components.push_back(std::move(component));
		return ptr;
	}

	template<typename T>
	T* GetComponent()
	{
		for (auto& component : m_components)
		{
			if (T* found = dynamic_cast<T*>(component.get()))
			{
				return found;
			}
		}
		return nullptr;
	}
	std::wstring GetName() { return m_name; };
	void SetName(std::wstring name) { m_name = name; };
	void SetParent(GameObject parent);
	virtual void Init(ID3D11Device* device);
	virtual void Update(float deltatime);
	Transform* transform = nullptr;
	bool isDestroy = false;
private:
	std::vector<std::unique_ptr<Component>> m_components;
	std::wstring m_name;
	GameObject* parent;
};