#include "Scene.h"
#include "../Core/Renderer.h"

	static float rotx = 0;

void Scene::Init(ID3D11Device* device, ID3D11DeviceContext* context, Renderer& renderer)
{
	GameObject cube;
	cube.transform.SetPosition(0.0f, 0.0f, 0.0f);
	cube.transform.SetRotation(0.0f, -45.0f, 0.0f);
	cube.LoadMesh(device); 
	m_object_list.push_back(cube);
}

void Scene::Update(ID3D11DeviceContext* context, UINT width, UINT height, Renderer& renderer)
{
	rotx += 1.0f;
	for (GameObject& obj : m_object_list)
	{
		obj.transform.SetRotation(rotx, -45.0f, 0.0f);
		obj.Update(0.016f); //HARDCODE DELTA NEED CHANGE LATER
	}

	renderer.Update(context, width, height, m_camera, m_object_list[0].transform);
}

void Scene::Draw(ID3D11DeviceContext* context, Renderer& renderer)
{
	for (GameObject& obj : m_object_list)
	{
		obj.mesh.Draw(context);
	}
}