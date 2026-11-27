#pragma once
#include "IScene.h"
#include "../Component/CameraComponent.h"
#include "GameObject.h"
#include "GameTime.h"

class BaseScene : public IScene
{
public:
	BaseScene() = default;
	void Resize(UINT width, UINT height) override { m_width = width; m_height = height; } // R09: the projection follows

	template <typename T, typename... Args>
	T* AddObject(Args&&... args)
	{
		std::unique_ptr<T> obj = std::make_unique<T>(std::forward<Args>(args)...);
		obj->Init(m_device);
		T* raw = obj.get();
		m_objects.push_back(std::move(obj));
		return raw;
	}

	template <typename T>
	T* GetGameObject()
	{
		for (auto& obj : m_objects)
		{
			if (obj && typeid(*obj) == typeid(T))
			{
				return static_cast<T*>(obj.get());
			}
		}
		return nullptr;
	}

	template <typename T>
	std::vector<T*> GetComponents()
	{
		std::vector<T*> componentList{};
		for (auto& obj : m_objects)
		{
			auto component = obj->GetComponent<T>();
			if (component != nullptr)
			{
				componentList.push_back(component);
			}
		}

		return componentList;
	}

	template <typename T>
	std::vector<T*> GetGameObjects()
	{
		std::vector<T*> result;
		for (auto& obj : m_objects)
		{
			if (obj && typeid(*obj) == typeid(T))
			{
				result.push_back(static_cast<T*>(obj.get()));
			}
		}
		return result;
	}

	void UpdateObjects(float delta)
	{
		for (auto& obj : m_objects)
		{
			if (obj && !obj->isDestroy)
			{
				obj->Update(delta);
			}
		}

		std::erase_if(m_objects,
			[](const std::unique_ptr<GameObject>& obj)
			{
				return obj == nullptr || obj->isDestroy;
			});
	}

	// each object on its own GameTime channel: its delta is realDelta x its scale, and inside its update every
	// GetTimeScale() (its timelines) reads that channel. With no one off the curve this is UpdateObjects(realDelta x curve).
	void UpdateObjectsOnChannels(float realDelta)
	{
		for (auto& obj : m_objects)
		{
			if (obj && !obj->isDestroy)
			{
				GameTime::Scope scope(obj.get());
				obj->Update(realDelta * GameTime::GetTimeScale());
			}
		}

		std::erase_if(m_objects,
			[](const std::unique_ptr<GameObject>& obj)
			{
				return obj == nullptr || obj->isDestroy;
			});
	}

protected:
	std::vector<std::unique_ptr<GameObject>> m_objects;
	ID3D11Device* m_device;
	ID3D11DeviceContext* m_context;
	Renderer* m_renderer;
	CameraComponent* m_camera = nullptr;
	UINT m_width;
	UINT m_height;
};