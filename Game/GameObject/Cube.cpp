#include "Cube.h"
#include <string>

Cube::Cube()
{
	m_mesh = AddComponent<Mesh>();
}

void Cube::Init(ID3D11Device* device)
{
	// Cube Geometry
	VERTEX cubeVertices[] =
	{
		{{-0.5f,-0.5f,-0.5f}, {0.0f, 0.0f}, { 0.0f, 0.0f, 0.0f, 1.0f }},
		{{-0.5f,-0.5f, 0.5f}, {0.0f, 0.0f}, {0.0f, 0.0f, 1.0f, 1.0f}},
		{{-0.5f, 0.5f,-0.5f}, {0.0f, 0.0f}, {0.0f, 1.0f, 0.0f, 1.0f}},
		{{-0.5f, 0.5f, 0.5f}, {0.0f, 0.0f}, {1.0f, 1.0f, 1.0f, 1.0f}},

		{{0.5f,-0.5f,-0.5f}, {0.0f, 0.0f}, {1.0f, 0.0f, 0.0f, 1.0f}},
		{{0.5f,-0.5f, 0.5f}, {0.0f, 0.0f}, {1.0f, 0.0f, 1.0f, 1.0f}},
		{{0.5f, 0.5f,-0.5f}, {0.0f, 0.0f}, {1.0f, 1.0f, 0.0f, 1.0f}},
		{{0.5f, 0.5f, 0.5f}, {0.0f, 0.0f}, {1.0f, 1.0f, 1.0f, 1.0f}},
	};

	// Create index buffer
	UINT cubeIndices[] =
	{
		0,1,2, //-x
		1,3,2,

		4,6,5, //+x
		5,6,7,

		0,5,1, //-y
		0,4,5,

		2,7,6, //+y
		2,3,7,

		0,2,6, //-z
		0,6,4,

		1,7,3, //+z
		1,5,7,
	};

	// Create cube object
	m_mesh->SetGeometry(cubeVertices, ARRAYSIZE(cubeVertices), cubeIndices, ARRAYSIZE(cubeIndices));
	transform->SetPosition(0.0f, 0.0f, 0.0f);
	transform->SetRotation(0.0f, -45.0f, 0.0f);
	GameObject::Init(device);
}

void Cube::Update(float deltatime)
{
	transform->SetRotation(transform->GetRotation().x, transform->GetRotation().y, transform->GetRotation().z + 50.0f * deltatime);
	GameObject::Update(deltatime);
}
