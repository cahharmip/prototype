#pragma once
#include "../Component/Transform.h"
#include "../Component/Mesh.h"

class GameObject
{
public:
	Transform transform;
	Mesh mesh;

	void LoadMesh(ID3D11Device* device);
	void Init();
	void Update(float deltatime);
private:
};