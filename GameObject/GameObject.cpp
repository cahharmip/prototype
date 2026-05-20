#include "GameObject.h"

void GameObject::LoadMesh(ID3D11Device* device)
{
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
		0,2,1, //-x
		1,2,3,

		4,5,6, //+x
		5,7,6,

		0,1,5, //-y
		0,5,4,

		2,6,7, //+y
		2,7,3,

		0,4,6, //-z
		0,6,2,

		1,3,7, //+z
		1,7,5,
	};

	mesh.Load(device, cubeVertices, ARRAYSIZE(cubeVertices), cubeIndices, ARRAYSIZE(cubeIndices));
}

void GameObject::Init()
{
	
}

void GameObject::Update(float deltaTime)
{
	//ex. physic, animation
}