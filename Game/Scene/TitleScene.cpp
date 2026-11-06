#include "TitleScene.h"
#include "../../Engine/Core/Renderer.h"
#include "../../Engine/Core/InputManager.h"
#include "../../Engine/Core/SceneManager.h"

void TitleScene::Init(ID3D11Device* device, ID3D11DeviceContext* context, Renderer* renderer, UINT width, UINT height)
{
	m_renderer = renderer;
	m_context = context;
	m_device = device;
	m_main_camera = std::make_unique<MainCamera>();
	m_main_camera->Init(device);
	m_camera = m_main_camera->GetComponent<CameraComponent>();
}

void TitleScene::Update(uint64_t deltaTime)
{
	float dT_f = deltaTime / 1000000.0f;
	m_camera->Update(dT_f);
	InputManager& input = InputManager::Get();
	if (input.IsKeyDown('C'))
	{
		SceneManager::GetInstance().SetScene("DemoScene");
	}
}

void TitleScene::Draw(uint64_t deltaTime)
{
	DirectX::XMMATRIX view = m_camera->GetViewMatrix();
	DirectX::XMMATRIX projection = m_camera->GetProjectionMatrix(m_width, m_height);
	DirectX::XMFLOAT3 camPos = m_main_camera->transform->GetPosition();

	// upload b0 once
	m_renderer->UpdateFrame(m_context, view, projection, {1.0f, 1.0f, 1.0f}, { 1.0f, 1.0f, 1.0f, 1.0f }, { 1.0f, 1.0f, 1.0f, 1.0f }, camPos);
}

void TitleScene::Dispose()
{
}
