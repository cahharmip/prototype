#include "Floor.h"

void Floor::Init(ID3D11Device* device)
{
	m_mesh = AddComponent<MeshRenderer>();

	// fully transparent: the skybox already provides a horizon color at ground
	// level, so the floor's only remaining job is to receive the blob shadow.
	DirectX::XMFLOAT4 transparent = { 0.0f, 0.0f, 0.0f, 0.0f };

	VERTEX quad[4] = {
		{ {-0.5f, 0.0f, -0.5f}, {0.0f, 1.0f}, transparent, {0.0f, 1.0f, 0.0f}, {0,0,0,0}, {0.0f,0.0f,0.0f,0.0f} },
		{ { 0.5f, 0.0f, -0.5f}, {1.0f, 1.0f}, transparent, {0.0f, 1.0f, 0.0f}, {0,0,0,0}, {0.0f,0.0f,0.0f,0.0f} },
		{ { 0.5f, 0.0f,  0.5f}, {1.0f, 0.0f}, transparent, {0.0f, 1.0f, 0.0f}, {0,0,0,0}, {0.0f,0.0f,0.0f,0.0f} },
		{ {-0.5f, 0.0f,  0.5f}, {0.0f, 0.0f}, transparent, {0.0f, 1.0f, 0.0f}, {0,0,0,0}, {0.0f,0.0f,0.0f,0.0f} },
	};
	UINT idx[6] = { 0, 1, 2, 0, 2, 3 };
	m_mesh->SetGeometry(quad, 4, idx, 6);

	GameObject::Init(device);

	m_mesh->GetMaterial().Create(device, L"Engine/Shader/DefaultVertexShader.hlsl", L"Engine/Shader/BlinnPhongPixelShader.hlsl");
	m_mesh->GetMaterial().SetSpecularIntensity(0.0f);
	m_mesh->SetAlphaBlend(true);

	transform->SetScale(60.0f, 1.0f, 60.0f);
	transform->SetPosition(0.0f, 0.0f, 0.0f);

	SetName(L"Floor");
}
