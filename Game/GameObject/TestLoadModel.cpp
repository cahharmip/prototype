#include "TestLoadModel.h"
#include "../../Engine/Core/ModelLoader.h"
#include "../../Engine/Core/InputManager.h"
#include <iterator>

TestLoadModel::TestLoadModel()
{
	m_mesh = AddComponent<MeshRenderer>();
	m_collider = AddComponent<SphereCollider>();
	m_skeleton = AddComponent<Skeleton>();
	m_animator = AddComponent<Animator>();

}

void TestLoadModel::Init(ID3D11Device* device) {
	std::vector<VERTEX> vertices;
	std::vector<UINT> indices;
	std::vector<unsigned char> texData;

	std::string modelPath = "Game/Assets/Model/paladin_model.fbx";
	if (!m_mesh->Load(modelPath, ""))
	{
		MessageBox(nullptr, L"MeshRenderer: Model Load failed", L"Error", MB_OK);
	}

	std::string animpath[] = { 
		"Game/Assets/Animations/Player/normal_attack_animation.fbx",
		"Game/Assets/Animations/Player/run_animation.fbx",
		"Game/Assets/Animations/Player/standing_idle_animation.fbx",
	};

	std::string animname[] = {"normal_attack", "run", "idle" };

	for (int i = 0; i < std::size(animpath); ++i)
	{
		if (!ResourceManager::GetInstance().LoadAnimation(animpath[i], animname[i], modelPath))
		{
			MessageBox(nullptr, L"Animation: Animation Load failed", L"Error", MB_OK);
		}
	}

	transform->SetRotation(0.0f, 180.0f, 0.0f);
	GameObject::Init(device); //create m_mesh first
	m_mesh->GetMaterial().Create(device, L"Engine/Shader/SkinnedVertexShader.hlsl", L"Engine/Shader/BlinnPhongPixelShader.hlsl");
	m_mesh->GetMaterial().SetSpecularIntensity(0.5f);
	m_collider->SetRadius(1.0f);
	m_skeleton->BindMesh(m_mesh->GetMeshData());
	m_animator->SetCurrentAnimation(ResourceManager::GetInstance().GetAnimationData("run"));
}

void TestLoadModel::Update(float deltaTime)
{
	GameObject::Update(deltaTime);
	InputManager& input = InputManager::Get();

	float speed = m_moveSpeed * deltaTime;
	DirectX::XMFLOAT3 pos = transform->GetPosition();
	DirectX::XMFLOAT3 rot = transform->GetRotation();
	DirectX::XMFLOAT3 forward = {};
	forward.x = sinf(DirectX::XMConvertToRadians(rot.y));
	forward.z = cosf(DirectX::XMConvertToRadians(rot.y));
	if (input.IsKeyDown('W'))
	{
		pos.x += forward.x * speed;
		pos.z += forward.z * speed;
		m_animator->SetCurrentAnimation(ResourceManager::GetInstance().GetAnimationData("run"));
	}
	if (input.IsKeyDown('S'))
	{
		pos.x -= forward.x * speed;
		pos.z -= forward.z * speed;
		m_animator->SetCurrentAnimation(ResourceManager::GetInstance().GetAnimationData("run"));
	}
	if (input.IsKeyDown('D'))
	{
		pos.x -= speed;
		m_animator->SetCurrentAnimation(ResourceManager::GetInstance().GetAnimationData("run"));
	}
	if (input.IsKeyDown('A'))
	{
		pos.x += speed;
		m_animator->SetCurrentAnimation(ResourceManager::GetInstance().GetAnimationData("run"));
	}
	if (input.IsKeyDown('J'))
	{
		m_animator->SetCurrentAnimation(ResourceManager::GetInstance().GetAnimationData("normal_attack"));
	}
	if (input.IsKeyDown('K'))
	{
		m_animator->SetCurrentAnimation(ResourceManager::GetInstance().GetAnimationData("idle"));
	}
	if (input.IsKeyDown('E')) { pos.y += speed; }
	if (input.IsKeyDown('Q')) { pos.y -= speed; }
	if (input.IsKeyDown('R')) { rot.y += speed * 100.0f; }
	if (input.IsKeyPressed('Z')) { Debug::Log(std::to_wstring(pos.x) + L" " + std::to_wstring(pos.x) + L" " + std::to_wstring(pos.x) + L"\n"); }
	transform->SetPosition(pos);
	transform->SetRotation(rot);
}

