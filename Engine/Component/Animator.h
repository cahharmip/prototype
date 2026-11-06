#pragma once
#include "Component.h"
#include "AnimationData.h"
#include "MeshRenderer.h"
#include "../Core/ResourceManager.h"
#include "../Core/HitboxDebugRenderer.h"
#include "../Component/MeshData.h"

class Animator : public Component
{
public:
	~Animator() override = default;
	void Init(ID3D11Device* device) override;
	void Update(float deltatime) override;
	void ForceUpdateAnimation(AnimationData* animation, float frame);
	void SetCurrentAnimation(AnimationData& currentAnimation);
	void AddDebugRenderer(HitboxDebugRenderer* debugrenderer);
	void SetPlaySpeed(float newPlaySpeed) { playSpeed = newPlaySpeed; };
	void ApplyPose(const AnimationFrame& pose);
private:
	void BlendUpdate(float deltatime);//TODO

	const AnimationData* m_currentAnimation = nullptr;
	AnimationFrame m_pose;
	
	double m_current_time = 0.0;
	float playSpeed = 1.0f;
};