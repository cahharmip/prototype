#pragma once
#include "BaseCollider.h"

class SphereCollider : public BaseCollider
{
public:
	~SphereCollider() override = default;
	void Init(ID3D11Device* device) override;
	void Update(float deltaTime) override;
private:
	float m_radius = 1.0f;
};