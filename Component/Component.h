#pragma once
#include "../../pch.h"
class GameObject;

class Component 
{
public:
	virtual void Init(ID3D11Device* device) {};
	virtual void Update(float deltatime) {};
	virtual ~Component() = default;

	GameObject* gameObject = nullptr;
};
