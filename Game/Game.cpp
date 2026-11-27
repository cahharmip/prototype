#include "Game.h"
#include "../Engine/Core/Renderer.h"
#include "../Engine/Core/SceneManager.h"
#include "../Game/Scene/DemoScene.h"
#include "../Game/Scene/TitleScene.h"
#include "../Game/Scene/LookDevScene.h"
#include "../Engine/Core/InputManager.h"
#include "../Engine/Core/Headless.h"

void Game::Init(ID3D11Device* device, ID3D11DeviceContext* context, Renderer* renderer, UINT width, UINT height)
{
	SceneManager::Init(device, context, renderer, width, height);
	// R09: the look profiles and the fight tuning are data files; missing files = the code defaults
	renderer->SetLookFolder("Game/Assets/Look/");
	m_fightTuning.Load("Game/Assets/Tuning/fight.json");
	SceneManager::GetInstance().RegisterScene("DemoScene", std::make_unique<DemoScene>(m_fightTuning));
	SceneManager::GetInstance().RegisterScene("TitleScene", std::make_unique<TitleScene>());
	SceneManager::GetInstance().RegisterScene("LookDevScene", std::make_unique<LookDevScene>(m_fightTuning));
	// headless: the script's tick 0 is the first fight tick, so it starts in the fight, not at the title
	SceneManager::GetInstance().SetScene(Headless::Active() ? "DemoScene" : "TitleScene");
}

void Game::Update(uint64_t deltaTime)
{
	SceneManager::GetInstance().UpdateCurrentScene(deltaTime);

	// F2 from anywhere: the look-dev scene, or back to the fight from it. Checked per tick, after the scene's
	// update (the scene switch never lands in the middle of one).
	if (InputManager::Get().IsKeyPressed(VK_F2))
	{
		SceneManager& scenes = SceneManager::GetInstance();
		const bool inLookDev = dynamic_cast<LookDevScene*>(scenes.GetCurrentScene()) != nullptr;
		scenes.SetScene(inLookDev ? "DemoScene" : "LookDevScene");
	}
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