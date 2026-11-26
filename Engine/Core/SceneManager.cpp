#include "SceneManager.h"
#include "IScene.h"

SceneManager* SceneManager::m_instance = nullptr;

SceneManager& SceneManager::GetInstance()
{
	return *m_instance;
}

void SceneManager::Init(ID3D11Device* device, ID3D11DeviceContext* context, Renderer* renderer, UINT width, UINT height)
{

	m_instance = new SceneManager(device, context, renderer, width, height);
}

void SceneManager::UpdateCurrentScene(uint64_t deltaTime)
{
	m_scenes_list.at(m_current_scene)->Update(deltaTime);
}

void SceneManager::DrawCurrentScene(uint64_t deltaTime)
{
	m_scenes_list.at(m_current_scene)->Draw(deltaTime);
}

void SceneManager::RegisterScene(std::string name, std::unique_ptr<IScene> scene)
{
	m_scenes_list.insert({ name, std::move(scene) });
}

void SceneManager::SetScene(std::string name)
{
	if (m_current_scene != "") m_scenes_list[m_current_scene]->Dispose();
	m_current_scene = name;
	m_scenes_list.at(m_current_scene)->Init(m_device, m_context, m_renderer, m_width, m_height);
}

IScene* SceneManager::GetCurrentScene()
{
	return m_scenes_list[m_current_scene].get();
}

void SceneManager::DisposeAllScene()
{
	//
}

void SceneManager::Resize(UINT width, UINT height)
{
	m_width = width;
	m_height = height;
	if (m_current_scene != "") m_scenes_list.at(m_current_scene)->Resize(width, height);
}
