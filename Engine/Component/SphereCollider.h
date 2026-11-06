#pragma once
#include "BaseCollider.h"

class SphereCollider : public BaseCollider
{
public:
	SphereCollider();
	~SphereCollider() override = default;
	void Init(ID3D11Device* device) override;
	void Update(float deltaTime) override;
	float GetRadius() const { return m_radius; }
	void SetRadius(float newRad) { m_radius = newRad; }
	void SetCenterOffset(DirectX::XMFLOAT3 newoOffset) { offset = newoOffset; }
	DirectX::XMFLOAT3 GetCenterOffset() const { return offset; }
	void DrawDebug(HitboxDebugRenderer& debugRenderer) const override;
private:
	float m_radius = 1.0f;
	DirectX::XMFLOAT3 offset{};
};