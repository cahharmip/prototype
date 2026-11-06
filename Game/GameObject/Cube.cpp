#include "Cube.h"
#include <string>

Cube::Cube()
{
	m_mesh = AddComponent<MeshRenderer>();
}

void Cube::Init(ID3D11Device* device)
{
	// Cube Geometry
    VERTEX cubeVertices[] =
    {
        // Front face (-z)
        {{ 0.5f,  0.5f, -0.5f}, {0.0f, 0.0f}, {1.0f, 0.0f, 0.0f, 1.0f}, { 0.0f,  0.0f, -1.0f }},
        {{-0.5f,  0.5f, -0.5f}, {1.0f, 0.0f}, {1.0f, 0.0f, 0.0f, 1.0f}, { 0.0f,  0.0f, -1.0f }},
        {{-0.5f, -0.5f, -0.5f}, {1.0f, 1.0f}, {1.0f, 0.0f, 0.0f, 1.0f}, { 0.0f,  0.0f, -1.0f }},
        {{ 0.5f, -0.5f, -0.5f}, {0.0f, 1.0f}, {1.0f, 0.0f, 0.0f, 1.0f}, { 0.0f,  0.0f, -1.0f }},

        // Back face (+z)
        {{-0.5f,  0.5f,  0.5f}, {0.0f, 0.0f}, {0.0f, 1.0f, 0.0f, 1.0f}, { 0.0f,  0.0f, 1.0f }},
        {{ 0.5f,  0.5f,  0.5f}, {1.0f, 0.0f}, {0.0f, 1.0f, 0.0f, 1.0f}, { 0.0f,  0.0f, 1.0f }},
        {{ 0.5f, -0.5f,  0.5f}, {1.0f, 1.0f}, {0.0f, 1.0f, 0.0f, 1.0f}, { 0.0f,  0.0f, 1.0f }},
        {{-0.5f, -0.5f,  0.5f}, {0.0f, 1.0f}, {0.0f, 1.0f, 0.0f, 1.0f}, { 0.0f,  0.0f, 1.0f }},

        // Left face (-x)
        {{-0.5f,  0.5f, -0.5f}, {0.0f, 0.0f}, {0.0f, 0.0f, 1.0f, 1.0f}, { -1.0f,  0.0f, 0.0f }},
        {{-0.5f,  0.5f,  0.5f}, {1.0f, 0.0f}, {0.0f, 0.0f, 1.0f, 1.0f}, { -1.0f,  0.0f, 0.0f }},
        {{-0.5f, -0.5f,  0.5f}, {1.0f, 1.0f}, {0.0f, 0.0f, 1.0f, 1.0f}, { -1.0f,  0.0f, 0.0f }},
        {{-0.5f, -0.5f, -0.5f}, {0.0f, 1.0f}, {0.0f, 0.0f, 1.0f, 1.0f}, { -1.0f,  0.0f, 0.0f }},

        // Right face (+x)
        {{ 0.5f,  0.5f,  0.5f}, {0.0f, 0.0f}, {1.0f, 1.0f, 0.0f, 1.0f}, { 1.0f,  0.0f, 0.0f }},
        {{ 0.5f,  0.5f, -0.5f}, {1.0f, 0.0f}, {1.0f, 1.0f, 0.0f, 1.0f}, { 1.0f,  0.0f, 0.0f }},
        {{ 0.5f, -0.5f, -0.5f}, {1.0f, 1.0f}, {1.0f, 1.0f, 0.0f, 1.0f}, { 1.0f,  0.0f, 0.0f }},
        {{ 0.5f, -0.5f,  0.5f}, {0.0f, 1.0f}, {1.0f, 1.0f, 0.0f, 1.0f}, { 1.0f,  0.0f, 0.0f }},

        // Top face (+y)
        {{ 0.5f,  0.5f,  0.5f}, {0.0f, 0.0f}, {0.0f, 1.0f, 1.0f, 1.0f}, { 0.0f,  1.0f, 0.0f }},
        {{-0.5f,  0.5f,  0.5f}, {1.0f, 0.0f}, {0.0f, 1.0f, 1.0f, 1.0f}, { 0.0f,  1.0f, 0.0f }},
        {{-0.5f,  0.5f, -0.5f}, {1.0f, 1.0f}, {0.0f, 1.0f, 1.0f, 1.0f}, { 0.0f,  1.0f, 0.0f }},
        {{ 0.5f,  0.5f, -0.5f}, {0.0f, 1.0f}, {0.0f, 1.0f, 1.0f, 1.0f}, { 0.0f,  1.0f, 0.0f }},

        // Bottom face (-y)
        {{ 0.5f, -0.5f, -0.5f}, {0.0f, 0.0f}, {1.0f, 0.0f, 1.0f, 1.0f}, { 0.0f,  -1.0f, 0.0f }},
        {{-0.5f, -0.5f, -0.5f}, {1.0f, 0.0f}, {1.0f, 0.0f, 1.0f, 1.0f}, { 0.0f,  -1.0f, 0.0f }},
        {{-0.5f, -0.5f,  0.5f}, {1.0f, 1.0f}, {1.0f, 0.0f, 1.0f, 1.0f}, { 0.0f,  -1.0f, 0.0f }},
        {{ 0.5f, -0.5f,  0.5f}, {0.0f, 1.0f}, {1.0f, 0.0f, 1.0f, 1.0f}, { 0.0f,  -1.0f, 0.0f }},
    };

    UINT cubeIndices[] =
    {
        0,  1,  2,  0,  2,  3,  // Front
        4,  5,  6,  4,  6,  7,  // Back
        8,  9,  10, 8,  10, 11, // Left
        12, 13, 14, 12, 14, 15, // Right
        16, 17, 18, 16, 18, 19, // Top
        20, 21, 22, 20, 22, 23, // Bottom
    };

	// Create cube object
	m_mesh->SetGeometry(cubeVertices, ARRAYSIZE(cubeVertices), cubeIndices, ARRAYSIZE(cubeIndices));
	transform->SetPosition(0.0f, 0.0f, 0.0f);
	GameObject::Init(device);
}

void Cube::Update(float deltatime)
{
	transform->SetRotation(transform->GetRotation().x, transform->GetRotation().y, transform->GetRotation().z + 50.0f * deltatime);
	GameObject::Update(deltatime);
}
