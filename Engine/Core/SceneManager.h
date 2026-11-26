#pragma once
#include "../pch.h"
#include "../Core/Renderer.h"
#include <unordered_map>
#include <memory>

class IScene;

class SceneManager
{
public:
	static SceneManager& GetInstance();

	SceneManager() = delete;
	SceneManager(ID3D11Device* device, ID3D11DeviceContext* context, Renderer* renderer, UINT width, UINT height) : m_device(device), m_context(context), m_renderer(renderer), m_width(width), m_height(height) {}

	static void Init(ID3D11Device* device, ID3D11DeviceContext* context, Renderer* renderer, UINT width, UINT height);
	
	void UpdateCurrentScene(uint64_t deltaTime);
	void DrawCurrentScene(uint64_t deltaTime);
	void RegisterScene(std::string sceneName, std::unique_ptr<IScene> sceneInstance);
	void SetScene(std::string sceneName);
	IScene* GetCurrentScene();
	void Resize(UINT width, UINT height); // R09: the next scene's Init and the current scene both get the new size
	void DisposeAllScene();
private:
	static SceneManager* m_instance;
	std::unordered_map<std::string, std::unique_ptr<IScene>> m_scenes_list;
	ID3D11Device* m_device = nullptr;
	ID3D11DeviceContext* m_context = nullptr;
	Renderer* m_renderer = nullptr;
	std::string m_current_scene;
	UINT m_width;
	UINT m_height;
};