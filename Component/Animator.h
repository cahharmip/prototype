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
	void ForceUpdateAnimation(AnimationData* animation, int frame);
	void SetCurrentAnimation(AnimationData& currentAnimation);
	void AddDebugRenderer(HitboxDebugRenderer* debugrenderer);
	void SetPlaySpeed(float newPlaySpeed) { playSpeed = newPlaySpeed; };
	bool IsOverrideUpdate = false;
private:
	void BlendUpdate(float deltatime);//TODO

	AnimationData m_currentAnimationData;
	
	float m_current_frame = 0.0f;
	float playSpeed = 1.0f;
};