#include "Scene.h"
#include "../Core/Renderer.h"

void Scene::Init(ID3D11DeviceContext* context, Renderer& renderer)
{
	renderer.CreateCube(context);
}

void Scene::Update(ID3D11DeviceContext* context, UINT width, UINT height, Renderer& renderer)
{
	renderer.Update(context, width, height, m_camera);
}

void Scene::Draw(ID3D11DeviceContext* context, Renderer& renderer)
{
	renderer.Draw(context);
}