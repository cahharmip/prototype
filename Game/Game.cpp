#include "Game.h"
#include "../Engine/Core/SceneManager.h"
#include "../Game/Scene/DemoScene.h"
#include "../Game/Scene/TitleScene.h"
#include "../Game/Scene/LookDevScene.h"

void Game::Init(ID3D11Device* device, ID3D11DeviceContext* context, Renderer* renderer, UINT width, UINT height)
{
	SceneManager::Init(device, context, renderer, width, height);
	SceneManager::GetInstance().RegisterScene("DemoScene", std::make_unique<DemoScene>());
	SceneManager::GetInstance().RegisterScene("TitleScene", std::make_unique<TitleScene>());
	SceneManager::GetInstance().RegisterScene("LookDevScene", std::make_unique<LookDevScene>());
	SceneManager::GetInstance().SetScene("TitleScene");
}

void Game::Update(uint64_t deltaTime)
{
	SceneManager::GetInstance().UpdateCurrentScene(deltaTime);
}

void Game::Draw(uint64_t deltaTime)
{
	SceneManager::GetInstance().DrawCurrentScene(deltaTime);
}

void Game::Dispose()
{
	SceneManager::GetInstance().DisposeAllScene();
}

IGame* CreateGame() { return new Game; }