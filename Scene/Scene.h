#pragma once
#include "../../pch.h"
#include "../GameObject/GameObject.h"
#include "../Core/Camera.h"

class Renderer;

class Scene
{
public:
	void Init(ID3D11Device* device, ID3D11DeviceContext* context, Renderer& renderer);
	void Update(ID3D11DeviceContext* context, UINT width, UINT height, Renderer& renderer);
	void Draw(ID3D11DeviceContext* context, Renderer& renderer);

	Camera& GetCamera() { return m_camera; }
private:
	Camera m_camera;
	std::vector<GameObject> m_object_list;
};