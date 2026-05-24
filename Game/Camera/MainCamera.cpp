#include "MainCamera.h"
#include "../../Core/InputManager.h"


void MainCamera::Init(ID3D11Device* device)
{
	InputManager::Get().SetCursorLocked(true);
	m_camera = AddComponent<CameraComponent>();
	transform->SetPosition(0.0f, 1.5f, -2.5f);
	GameObject::Init(device);
}

void MainCamera::Update(float deltatime)
{
	InputManager& input = InputManager::Get();

	float yawRad = DirectX::XMConvertToRadians(m_camera->m_yaw);
	float pitchRad = DirectX::XMConvertToRadians(m_camera->m_pitch);
	DirectX::XMFLOAT3 forward = {
		cosf(pitchRad) * sinf(yawRad),
		sinf(pitchRad),
		cosf(pitchRad) * cosf(yawRad)
	};

	DirectX::XMFLOAT3 right = {
		cosf(yawRad),
		0.0f,
		-sinf(yawRad)
	};

	float speed = m_moveSpeed * deltatime;
	DirectX::XMFLOAT3 pos = transform->GetPosition();

	if (input.IsKeyDown('W'))
	{
		pos.x += forward.x * speed;
		pos.y += forward.y * speed;
		pos.z += forward.z * speed;
	}
	if (input.IsKeyDown('S'))
	{
		pos.x -= forward.x * speed;
		pos.y -= forward.y * speed;
		pos.z -= forward.z * speed;
	}
	if (input.IsKeyDown('D'))
	{
		pos.x += right.x * speed;
		pos.y += right.y * speed;
		pos.z += right.z * speed;
	}
	if (input.IsKeyDown('A'))
	{
		pos.x -= right.x * speed;
		pos.y -= right.y * speed;
		pos.z -= right.z * speed;
	}
	if (input.IsKeyDown('E')) { pos.y += speed; }
	if (input.IsKeyDown('Q')) { pos.y -= speed; }
	if (input.IsKeyPressed('V')) { input.SetCursorLocked(false); }
	if (input.IsKeyPressed('C')) { input.SetCursorLocked(true); }

	m_camera->m_yaw += input.GetMouseDeltaX() * m_lookSpeed;
	m_camera->m_pitch += -input.GetMouseDeltaY() * m_lookSpeed;

	if (m_camera->m_pitch > 89.0f)
	{
		m_camera->m_pitch = 89.0f;
	}

	if (m_camera->m_pitch < -89.0f)
	{
		m_camera->m_pitch = -89.0f;
	}
	transform->SetPosition(pos.x, pos.y, pos.z);
	GameObject::Update(deltatime);
}