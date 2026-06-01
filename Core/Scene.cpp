#include "Scene.h"
#include "../Core/Renderer.h"

static float rotx = 0;

void Scene::Init(ID3D11Device* device, ID3D11DeviceContext* context, Renderer& renderer)
{
	// Main camera
	m_main_camera = std::make_unique<MainCamera>();
	m_main_camera->Init(device);
	m_camera = m_main_camera->GetComponent<CameraComponent>();

	//Model
	m_model = std::make_unique<TestLoadModel>();
	m_model->LoadTexture(device, L"Game/Assets/Model/texture-a.png");
	m_model->Init(device, "Game/Assets/Model/character-a.obj", true);
	DirectX::XMFLOAT3 m_model_pos = m_model->transform->GetPosition();
	m_model->GetComponent<Mesh>()->GetMaterial()->Create(device, L"Engine/Shader/DefaultVertexShader.hlsl", L"Engine/Shader/BlinnPhongPixelShader.hlsl");
	m_model->GetComponent<Mesh>()->GetMaterial()->SetSpecularIntensity(0.1f);
	m_object_list.push_back(std::move(m_model));

	// Cube 1
	m_cube = std::make_unique<Cube>();
	m_cube->Init(device);
	DirectX::XMFLOAT3 cube_pos = m_cube->transform->GetPosition();
	m_cube->transform->SetPosition(cube_pos.x, cube_pos.y, cube_pos.z + 5.0f);
	m_cube->GetComponent<Mesh>()->GetMaterial()->Create(device, L"Engine/Shader/DefaultVertexShader.hlsl", L"Engine/Shader/BlinnPhongPixelShader.hlsl");
	m_cube->GetComponent<Mesh>()->GetMaterial()->SetShininess(128.0f);
	m_object_list.push_back(std::move(m_cube));

	// Cube 2
	m_cube_2 = std::make_unique<Cube>();
	m_cube_2->GetComponent<Mesh>()->LoadTexture(device, L"Game/Assets/Texture/sad-cat-good-job-meme.png");
	m_cube_2->Init(device);
	m_cube_2->GetComponent<Mesh>()->GetMaterial()->Create(device, L"Engine/Shader/DefaultVertexShader.hlsl", L"Engine/Shader/DefaultPixelShader.hlsl");
	m_object_list.push_back(std::move(m_cube_2));

	// Directinal ligth
	m_directional_light = std::make_unique<DirectionalLight>();
	m_directional_light->Init(device);
	m_light = m_directional_light->GetComponent<LightComponent>();
}

void Scene::Update(ID3D11DeviceContext* context, UINT width, UINT height, Renderer& renderer)
{
	m_width = width;
	m_height = height;
	float deltatime_HARD = 0.016f;//HARDCODE DELTA NEED CHANGE LATER
	m_main_camera->Update(deltatime_HARD);
	for (std::unique_ptr<GameObject>& obj : m_object_list)
	{
		obj->Update(deltatime_HARD); 
	}
}

void Scene::Draw(ID3D11DeviceContext* context, Renderer& renderer)
{
	DirectX::XMMATRIX view = m_camera->GetViewMatrix();
	DirectX::XMMATRIX projection = m_camera->GetProjectionMatrix(m_width, m_height);
	DirectX::XMFLOAT3 camPos = m_main_camera->transform->GetPosition();
	
	// upload b0 once
	renderer.UpdateFrame(context, view, projection, m_light->GetDirection(), m_light->GetColor(), m_light->GetAmbient(), camPos);

	for (std::unique_ptr<GameObject>& obj : m_object_list)
	{
		//upload b1 per object
		renderer.UpdateObject(context, obj->transform->GetWorldMatrix());
		
		if (Mesh* mesh = obj->GetComponent<Mesh>())
		{
			mesh->Draw(context);
		}
	}
}