#pragma once
#include "../../GameObject/GameObject.h"
#include "../../Component/CameraComponent.h"

class MainCamera : public GameObject //!!We don't need to draw camera so don't put it in object_list!!
{
public:
	void Init(ID3D11Device* device) override;
	void Update(float deltatime) override;
private:
	CameraComponent* m_camera;
	float m_moveSpeed = 1.0f;
	float m_lookSpeed = 0.15f;
};