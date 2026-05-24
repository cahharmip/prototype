#include "Scene.h"
#include "../Core/Renderer.h"

static float rotx = 0;

void Scene::Init(ID3D11Device* device, ID3D11DeviceContext* context, Renderer& renderer)
{
	m_main_camera = std::make_unique<MainCamera>();
	m_main_camera->Init(device);
	m_cube = std::make_unique<Cube>();
	m_cube->Init(device);
	m_object_list.push_back(std::move(m_cube));
	m_camera = m_main_camera->GetComponent<CameraComponent>();
}

void Scene::Update(ID3D11DeviceContext* context, UINT width, UINT height, Renderer& renderer)
{
	m_width = width;
	m_height = height;
	float deltatime_HARD = 0.016f;//HARDCODE DELTA NEED CHANGE LATER
	m_main_camera->Update(deltatime_HARD);
	for (auto& obj : m_object_list)
	{
		obj->Update(deltatime_HARD); 
	}
}

void Scene::Draw(ID3D11DeviceContext* context, Renderer& renderer)
{
	DirectX::XMMATRIX view = m_camera->GetViewMatrix();
	DirectX::XMMATRIX projection = m_camera->GetProjectionMatrix(m_width, m_height);
	
	for (auto& obj : m_object_list)
	{
		DirectX::XMMATRIX world = obj->transform->GetWorldMatrix();
		renderer.Update(context, world, view, projection);
		
		if (Mesh* mesh = obj->GetComponent<Mesh>())
		{
			mesh->Draw(context);
		}
	}
}