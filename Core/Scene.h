#pragma once
#include "../../pch.h"
#include "../Core/GameObject.h"
#include "../../Game/GameObject/Cube.h"
#include "../../Game/GameObject/DirectionalLight.h"
#include "../../Game/Camera/MainCamera.h"
#include "../../Game/GameObject/TestLoadModel.h"
#include "../Component/CameraComponent.h"
#include "../Component/LightComponent.h"
#include <memory>

class Renderer;

class Scene
{
public:
	void Init(ID3D11Device* device, ID3D11DeviceContext* context, Renderer& renderer);
	void Update(ID3D11DeviceContext* context, UINT width, UINT height, Renderer& renderer);
	void Draw(ID3D11DeviceContext* context, Renderer& renderer);

private:
	std::vector<std::unique_ptr<GameObject>> m_object_list;
	std::unique_ptr<Cube>					m_cube = nullptr; // manifest only - owned by m_object_list after init
	std::unique_ptr<Cube>					m_cube_2 = nullptr; // manifest only - owned by m_object_list after init
	std::unique_ptr<MainCamera>				m_main_camera = nullptr;
	std::unique_ptr<DirectionalLight>		m_directional_light = nullptr;
	std::unique_ptr<TestLoadModel>			m_model = nullptr;
	CameraComponent*	m_camera = nullptr; //cache camera
	LightComponent*		m_light = nullptr; //cache light
	UINT m_width = 0;
	UINT m_height = 0;
};