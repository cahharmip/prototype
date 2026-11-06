#include "BlobShadow.h"

void BlobShadow::Init(ID3D11Device* device)
{
	m_mesh = AddComponent<MeshRenderer>();

	VERTEX quad[4] = {
		{ {-0.5f, 0.0f, -0.5f}, {0.0f, 1.0f}, {1.0f, 1.0f, 1.0f, 1.0f}, {0.0f, 1.0f, 0.0f}, {0,0,0,0}, {0.0f,0.0f,0.0f,0.0f} },
		{ { 0.5f, 0.0f, -0.5f}, {1.0f, 1.0f}, {1.0f, 1.0f, 1.0f, 1.0f}, {0.0f, 1.0f, 0.0f}, {0,0,0,0}, {0.0f,0.0f,0.0f,0.0f} },
		{ { 0.5f, 0.0f,  0.5f}, {1.0f, 0.0f}, {1.0f, 1.0f, 1.0f, 1.0f}, {0.0f, 1.0f, 0.0f}, {0,0,0,0}, {0.0f,0.0f,0.0f,0.0f} },
		{ {-0.5f, 0.0f,  0.5f}, {0.0f, 0.0f}, {1.0f, 1.0f, 1.0f, 1.0f}, {0.0f, 1.0f, 0.0f}, {0,0,0,0}, {0.0f,0.0f,0.0f,0.0f} },
	};
	UINT idx[6] = { 0, 1, 2, 0, 2, 3 };
	m_mesh->SetGeometry(quad, 4, idx, 6);

	GameObject::Init(device);

	m_mesh->GetMaterial().Create(device, L"Engine/Shader/DefaultVertexShader.hlsl", L"Engine/Shader/BlobShadowPixelShader.hlsl");
	m_mesh->SetAlphaBlend(true);

	transform->SetScale(1.5f, 1.0f, 1.5f);

	SetName(L"BlobShadow");
}

void BlobShadow::Update(float deltaTime)
{
	GameObject::Update(deltaTime);

	if (m_target != nullptr)
	{
		DirectX::XMFLOAT3 targetPos = m_target->transform->GetPosition();
		transform->SetPosition(targetPos.x, 0.01f, targetPos.z); // slightly above floor to avoid z-fighting
	}
}
